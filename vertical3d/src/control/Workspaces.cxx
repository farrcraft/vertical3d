/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Workspaces.h"

#include <api/asset/Json.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/view/AreaLayout.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>

namespace v3d::editor::control {

/**
 **/
Workspaces::Workspaces(const boost::shared_ptr<v3d::log::Logger>& logger) :
    logger_(logger) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Workspaces::readable(const boost::json::object& layout) {
    if (nameOf(layout).empty()) {
        return v3d::type::fail("a workspace has no name");
    }
    view::AreaLayout trial;
    if (const std::expected<void, v3d::type::Failure> read = trial.load(layout); !read) {
        return v3d::type::fail("the workspace " + nameOf(layout) + " cannot be read: " + read.error().reason);
    }
    return {};
}

/**
 **/
Workspaces::Found Workspaces::read(const boost::json::value& set) {
    Found found;
    const boost::json::array* layouts = set.is_object() ? v3d::asset::readArray(set.as_object(), SAVED) : nullptr;
    if (layouts == nullptr) {
        return found;
    }
    for (const boost::json::value& entry : *layouts) {
        const std::expected<void, v3d::type::Failure> usable = entry.is_object() ? readable(entry.as_object())
            : std::expected<void, v3d::type::Failure>(v3d::type::fail("a workspace is an object"));
        if (!usable) {
            found.leftOut.push_back(usable.error());
            continue;
        }
        const std::string name = nameOf(entry.as_object());
        const bool taken = std::ranges::any_of(found.workspaces, [&name](const boost::json::object& held) { return nameOf(held) == name; });
        if (taken) {
            found.leftOut.push_back({ .reason = "two workspaces are named " + name, .place = std::nullopt });
            continue;
        }
        found.workspaces.push_back(entry.as_object());
    }
    return found;
}

/**
 **/
void Workspaces::note(const Found& found) const {
    for (const v3d::type::Failure& left : found.leftOut) {
        logger_->get()->warn("A workspace is left out: {}", left.reason);
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Workspaces::load(const boost::json::object& shipped) {
    Found found = read(shipped);
    note(found);
    shipped_ = std::move(found.workspaces);
    all_ = shipped_;
    own_ = false;
    if (all_.empty()) {
        return v3d::type::fail(found.leftOut.empty() ? "the set holds no workspace" : found.leftOut.front().reason);
    }
    return {};
}

/**
 **/
void Workspaces::restore(const Stored& stored) {
    if (stored.saved != nullptr) {
        boost::json::object set;
        set[SAVED] = *stored.saved;
        Found own = read(set);
        note(own);
        if (!own.workspaces.empty()) {
            all_ = std::move(own.workspaces);
            own_ = true;
        }
    }
    projects_.clear();
    if (stored.projects == nullptr || !stored.projects->is_object()) {
        return;
    }
    for (const auto& [path, entry] : stored.projects->as_object()) {
        if (!entry.is_object()) {
            continue;
        }
        Record record;
        record.workspace = v3d::asset::readString(entry.as_object(), "workspace").value_or(std::string());
        if (const boost::json::object* layouts = v3d::asset::readObject(entry.as_object(), "layouts")) {
            for (const auto& [name, layout] : *layouts) {
                if (layout.is_object() && readable(layout.as_object())) {
                    record.layouts[std::string(name)] = layout.as_object();
                }
            }
        }
        if (!record.workspace.empty()) {
            projects_[std::string(path)] = std::move(record);
        }
    }
}

/**
 **/
const std::vector<boost::json::object>& Workspaces::all() const noexcept {
    return all_;
}

/**
 **/
std::size_t Workspaces::find(std::string_view name) const {
    const auto found = std::ranges::find_if(all_, [name](const boost::json::object& layout) { return nameOf(layout) == name; });
    return static_cast<std::size_t>(found - all_.begin());
}

/**
 **/
std::expected<void, v3d::type::Failure> Workspaces::keep(const boost::json::object& layout) {
    if (const std::expected<void, v3d::type::Failure> read = readable(layout); !read) {
        return read;
    }
    const std::size_t at = find(nameOf(layout));
    if (at < all_.size()) {
        all_[at] = layout;
    } else {
        all_.push_back(layout);
    }
    own_ = true;
    return {};
}

/**
 **/
bool Workspaces::reset(std::string_view name) {
    const auto shipped = std::ranges::find_if(shipped_, [name](const boost::json::object& layout) { return nameOf(layout) == name; });
    const std::size_t at = find(name);
    if (shipped == shipped_.end() || at >= all_.size()) {
        return false;
    }
    all_[at] = *shipped;
    return true;
}

/**
 **/
std::optional<boost::json::value> Workspaces::saved() const {
    if (!own_) {
        return std::nullopt;
    }
    boost::json::array set;
    for (const boost::json::object& layout : all_) {
        set.emplace_back(layout);
    }
    return boost::json::value(std::move(set));
}

/**
 **/
void Workspaces::remember(const Shown& shown, const boost::json::object& layout) {
    Record& record = projects_[shown.project];
    record.workspace = shown.workspace;
    record.layouts[shown.workspace] = layout;
}

/**
 **/
void Workspaces::forget(const Shown& shown) {
    const auto found = projects_.find(shown.project);
    if (found != projects_.end()) {
        found->second.layouts.erase(shown.workspace);
    }
}

/**
 **/
std::optional<Workspaces::Record> Workspaces::recall(const std::string& project) const {
    const auto found = projects_.find(project);
    if (found == projects_.end()) {
        return std::nullopt;
    }
    return found->second;
}

/**
 **/
std::size_t Workspaces::prune(const std::function<bool(const std::string& project)>& exists) {
    return std::erase_if(projects_, [&exists](const auto& entry) { return !exists(entry.first); });
}

/**
 **/
boost::json::value Workspaces::projects() const {
    boost::json::object all;
    for (const auto& [path, record] : projects_) {
        boost::json::object layouts;
        for (const auto& [name, layout] : record.layouts) {
            layouts[name] = layout;
        }
        all[path] = boost::json::object{ { "workspace", record.workspace }, { "layouts", std::move(layouts) } };
    }
    return all;
}

/**
 **/
boost::json::object Workspaces::exported(const boost::json::object& layout) {
    return boost::json::object{ { SAVED, boost::json::array{ layout } } };
}

/**
 **/
std::expected<std::vector<std::string>, v3d::type::Failure> Workspaces::imported(const boost::json::object& file) {
    const Found found = read(file);
    note(found);
    std::vector<std::string> names;
    for (const boost::json::object& layout : found.workspaces) {
        // read() kept only those keep() takes
        if (keep(layout)) {
            names.push_back(nameOf(layout));
        }
    }
    if (names.empty()) {
        return v3d::type::fail(found.leftOut.empty() ? "the file holds no workspace" : found.leftOut.front().reason);
    }
    return names;
}

/**
 **/
std::string Workspaces::nameOf(const boost::json::object& layout) {
    return v3d::asset::readString(layout, "name").value_or(std::string());
}

};  // namespace v3d::editor::control
