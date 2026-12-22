/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WorkspaceSwitcher.h"

#include <api/asset/File.h>
#include <api/asset/Json.h>
#include <api/asset/Writer.h>
#include <api/engine/Settings.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/event/State.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/shell/FileDialog.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/control/Workspaces.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/view/AreaLayout.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/optional/optional.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::project {

namespace {

/**
 * The files that hold workspaces.
 **/
v3d::ui::shell::FileDialog::Filter workspaceFiles() {
    return { .name = "Workspaces", .extensions = { ".json" } };
}

};  // namespace

/**
 **/
WorkspaceSwitcher::WorkspaceSwitcher(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void WorkspaceSwitcher::registerCommands(CommandTable* table) {
    auto change = [this, table](const std::string& name, const v3d::event::Commands::Handler& handler) {
        table->add(name, [this, handler](const v3d::event::Event& event) {
            handler(event);
            parts_.places.areasChanged();
        });
    };
    change("workspace::next", [this](const v3d::event::Event& event) {
        if (event.state() != v3d::event::State::Released) {
            step(1);
        }
    });
    change("workspace::previous", [this](const v3d::event::Event& event) {
        if (event.state() != v3d::event::State::Released) {
            step(-1);
        }
    });
    table->add("workspace::show", [this](const v3d::event::Event& event) {
        const boost::optional<v3d::event::EventData> data = event.data();
        if (event.state() == v3d::event::State::Released || !data || !std::holds_alternative<std::string>(*data)) {
            return;
        }
        std::ignore = open(std::get<std::string>(*data));
    });
    // a script names the workspace, where a tab hands workspace::show its name with the press
    table->script("workspace::open", { { "name", script::Type::Text } }, [this](script::Arguments* arguments) -> Ran {
        if (!arguments->has("name")) {
            return parts_.reporter.refuse("open: a workspace is named, such as Shading");
        }
        return open(arguments->text("name", []() { return std::string(); }));
    });
    change("workspace::save", [this](const v3d::event::Event&) {
        boost::json::object layout = arranged();
        layout["name"] = shown_;
        if (const std::expected<void, v3d::type::Failure> kept = workspaces_->keep(layout); !kept) {
            std::ignore = parts_.reporter.refuse("The workspace could not be saved: " + kept.error().reason);
            return;
        }
        record();
    });
    change("workspace::reset", [this](const v3d::event::Event&) {
        workspaces_->reset(shown_);
        workspaces_->forget({ .project = projectKey(), .workspace = shown_ });
        show(shown_);
        record();
    });
    change("workspace::export", [this](const v3d::event::Event&) { exportShown(); });
    change("workspace::import", [this](const v3d::event::Event&) { importChosen(); });
}

/**
 **/
Ran WorkspaceSwitcher::open(const std::string& name) {
    if (!parts_.places.layout || !workspaces_) {
        return parts_.reporter.refuse("open: there is no window to show a workspace in");
    }
    if (name == shown_) {
        return {};
    }
    // the arrangement left behind is kept, so coming back to the workspace finds it
    record();
    if (!show(name)) {
        return parts_.reporter.refuse("open: the workspace " + name + " cannot be shown");
    }
    record();
    parts_.places.areasChanged();
    parts_.reporter.logger->get()->info("Showing the {} workspace", shown_);
    return {};
}

/**
 **/
boost::json::object WorkspaceSwitcher::arranged() const {
    boost::json::object layout = parts_.places.layout->save();
    const boost::json::array windows = parts_.places.keptWindows ? parts_.places.keptWindows() : boost::json::array();
    if (!windows.empty()) {
        layout["windows"] = windows;
    }
    return layout;
}

/**
 **/
std::expected<void, v3d::type::Failure> WorkspaceSwitcher::start(const boost::json::object* shipped,
    const boost::shared_ptr<v3d::engine::Settings>& settings) {
    settings_ = settings;
    workspaces_ = boost::make_shared<control::Workspaces>(parts_.reporter.logger);
    if (shipped == nullptr) {
        return v3d::type::fail("the editor ships no workspaces, so it would have no views");
    }
    if (const std::expected<void, v3d::type::Failure> loaded = workspaces_->load(*shipped); !loaded) {
        return v3d::type::fail("the editor has no workspace it can read, so it would have no views: " + loaded.error().reason);
    }
    const std::string front = nameOf(workspaces_->all().front());
    std::string first = front;
    if (const boost::shared_ptr<v3d::engine::Settings>& store = settings_) {
        workspaces_->restore({ .saved = store->value(std::string(control::Workspaces::SAVED)),
            .projects = store->value(std::string(control::Workspaces::PROJECTS)) });
        const std::size_t pruned = workspaces_->prune([](const std::string& project) { return boost::filesystem::is_directory(project); });
        if (pruned > 0) {
            parts_.reporter.logger->get()->info("Forgot the arrangements of projects that no longer exist: {}", pruned);
        }
        first = store->text(std::string(control::Workspaces::LAST)).value_or(first);
    }
    // the project's own record wins over the workspace last shown
    if (const std::optional<control::Workspaces::Record> kept = workspaces_->recall(projectKey())) {
        first = kept->workspace;
    }
    parts_.places.layout = boost::make_shared<view::AreaLayout>();
    // the shipped workspaces were each read once already, so the first of them shows
    if (!show(first) && !show(front)) {
        return v3d::type::fail("the workspace " + front + " could not be shown");
    }
    return {};
}

/**
 **/
bool WorkspaceSwitcher::show(const std::string& name) {
    const control::Workspaces& workspaces = *workspaces_;
    const std::size_t index = workspaces.find(name);
    if (index >= workspaces.all().size()) {
        return false;
    }
    // the project's own arrangement of the workspace, when it has one, and the workspace as it
    // is kept otherwise
    const std::optional<control::Workspaces::Record> kept = workspaces.recall(projectKey());
    const auto arranged = kept ? kept->layouts.find(name) : decltype(kept->layouts.find(name))();
    const bool own = kept && arranged != kept->layouts.end();
    view::AreaLayout& layout = *parts_.places.layout;
    if (!layout.load(own ? arranged->second : workspaces.all()[index]) && (!own || !layout.load(workspaces.all()[index]))) {
        return false;
    }
    shown_ = name;
    // a workspace's windows come with it, and the last one's go
    if (parts_.places.reopen) {
        const boost::json::object& shownLayout = own ? arranged->second : workspaces.all()[index];
        const boost::json::array* windows = v3d::asset::readArray(shownLayout, "windows");
        parts_.places.reopen(windows != nullptr ? *windows : boost::json::array());
    }
    if (parts_.places.views) {
        parts_.places.areasChanged();
    }
    return true;
}

/**
 **/
void WorkspaceSwitcher::record() {
    if (!workspaces_ || !parts_.places.layout || shown_.empty()) {
        return;
    }
    workspaces_->remember({ .project = projectKey(), .workspace = shown_ }, arranged());
    saveSettings();
}

/**
 **/
void WorkspaceSwitcher::projectChanged() {
    const std::optional<control::Workspaces::Record> kept = workspaces_->recall(projectKey());
    if (kept && show(kept->workspace)) {
        return;
    }
    // a project with no record keeps the arrangement it was opened or saved in
    record();
}

/**
 **/
const std::string& WorkspaceSwitcher::shown() const noexcept {
    return shown_;
}

/**
 **/
const boost::shared_ptr<control::Workspaces>& WorkspaceSwitcher::workspaces() const noexcept {
    return workspaces_;
}

/**
 **/
std::string WorkspaceSwitcher::projectKey() const {
    if (!parts_.document) {
        return {};
    }
    return boost::filesystem::absolute(parts_.document->project()->directory()).lexically_normal().generic_string();
}

/**
 **/
std::string WorkspaceSwitcher::nameOf(const boost::json::object& workspace) {
    return std::string(v3d::asset::readString(workspace, "name").value_or(std::string()));
}

/**
 **/
void WorkspaceSwitcher::saveSettings() {
    const boost::shared_ptr<v3d::engine::Settings>& store = settings_;
    if (!store) {
        return;
    }
    store->set(std::string(control::Workspaces::PROJECTS), workspaces_->projects());
    if (const std::optional<boost::json::value> own = workspaces_->saved()) {
        store->set(std::string(control::Workspaces::SAVED), *own);
    }
    store->set(std::string(control::Workspaces::LAST), shown_);
    if (const std::expected<void, v3d::type::Failure> saved = store->save(); !saved) {
        parts_.reporter.logger->get()->warn("{}, so the workspaces last only until the editor quits", saved.error().describe());
    }
}

/**
 **/
void WorkspaceSwitcher::step(int step) {
    const std::size_t count = workspaces_->all().size();
    if (count < 2) {
        return;
    }
    // the arrangement left behind is kept, so coming back to the workspace finds it
    record();
    const std::size_t at = workspaces_->find(shown_);
    const std::size_t from = at < count ? at : 0;
    const std::size_t next = (from + count + static_cast<std::size_t>(step + static_cast<int>(count))) % count;
    show(nameOf(workspaces_->all()[next]));
    record();
    parts_.reporter.logger->get()->info("Showing the {} workspace", shown_);
}

/**
 **/
void WorkspaceSwitcher::exportShown() {
    parts_.choice.save(parts_.document->project()->directory().parent_path(), workspaceFiles(),
        [this](const boost::filesystem::path& file) {
            boost::json::object layout = arranged();
            layout["name"] = shown_;
            if (const std::expected<void, v3d::type::Failure> written = v3d::asset::writeDocument(file, boost::json::value(control::Workspaces::exported(layout)));
                !written) {
                std::ignore = parts_.reporter.refuse("The workspace could not be exported: " + written.error().reason);
                return;
            }
            parts_.reporter.logger->get()->info("Exported the {} workspace to {}", shown_, file.generic_string());
        });
}

/**
 **/
void WorkspaceSwitcher::importChosen() {
    parts_.choice.open(parts_.document->project()->directory().parent_path(), workspaceFiles(),
        [this](const boost::filesystem::path& chosen) {
            const std::optional<std::string> text = v3d::asset::readFile(chosen.string());
            boost::system::error_code error;
            const boost::json::value file = text ? boost::json::parse(*text, error) : boost::json::value();
            if (error || !file.is_object()) {
                std::ignore = parts_.reporter.refuse(chosen.generic_string() + " is not a JSON object, so it holds no workspace");
                return;
            }
            const std::expected<std::vector<std::string>, v3d::type::Failure> imported = workspaces_->imported(file.as_object());
            if (!imported) {
                std::ignore = parts_.reporter.refuse(chosen.generic_string() + " holds no workspace the editor can read: " + imported.error().reason);
                return;
            }
            const std::vector<std::string>& names = *imported;
            record();
            // an imported workspace is shown as it was exported
            workspaces_->forget({ .project = projectKey(), .workspace = names.front() });
            show(names.front());
            record();
        });
}

};  // namespace v3d::editor::app::project
