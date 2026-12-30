/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FileChoice.h"

#include <api/type/Failure.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/Reporter.h>

#include <algorithm>
#include <cctype>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor::app::project {

namespace {

/**
 * @return the directory, or the nearest above it that exists. A project not yet saved has no
 *         directory. Empty when none exists, which leaves the choice to the platform
 **/
boost::filesystem::path nearest(boost::filesystem::path directory) {
    boost::system::error_code error;
    while (!directory.empty() && !boost::filesystem::is_directory(directory, error)) {
        const boost::filesystem::path above = directory.parent_path();
        // a root is its own parent on some platforms
        directory = above == directory ? boost::filesystem::path() : above;
    }
    return directory;
}

/**
 * @return whether a file has one of the extensions, in either case
 **/
bool has(const boost::filesystem::path& file, const std::vector<std::string>& extensions) {
    std::string own = file.extension().string();
    std::ranges::transform(own, own.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return std::ranges::find(extensions, own) != extensions.end();
}

};  // namespace

/**
 **/
FileChoice::FileChoice(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void FileChoice::open(const boost::filesystem::path& directory, const v3d::ui::shell::FileDialog::Filter& kind, const Chosen& chosen) const {
    ask({ .mode = v3d::ui::shell::FileDialog::Mode::Open, .location = nearest(directory), .filters = { kind } }, chosen);
}

/**
 **/
void FileChoice::openSeveral(const boost::filesystem::path& directory, const v3d::ui::shell::FileDialog::Filter& kind, const SeveralChosen& chosen) const {
    const Parts parts = parts_;
    if (!parts.dialog) {
        std::ignore = parts.reporter.refuse("No file can be chosen: the editor has no window");
        return;
    }
    const std::expected<void, v3d::type::Failure> shown = parts.dialog->openSeveral({ .location = nearest(directory), .filters = { kind } },
        [parts, chosen](const v3d::ui::shell::FileDialog::Several& answer) {
            if (!answer) {
                std::ignore = parts.reporter.refuse("No file was chosen: " + answer.error().describe());
            } else if (*answer) {
                chosen(**answer);
            }
        });
    if (!shown) {
        std::ignore = parts.reporter.refuse("No file can be chosen: " + shown.error().describe());
    }
}

/**
 **/
void FileChoice::save(const boost::filesystem::path& directory, const std::optional<v3d::ui::shell::FileDialog::Filter>& kind, const Chosen& chosen) const {
    v3d::ui::shell::FileDialog::Request request = { .mode = v3d::ui::shell::FileDialog::Mode::Save, .location = nearest(directory) };
    std::vector<std::string> extensions;
    if (kind) {
        request.filters.push_back(*kind);
        extensions = kind->extensions;
    }
    const Parts parts = parts_;
    ask(request, [parts, extensions, chosen](const boost::filesystem::path& typed) {
        if (extensions.empty() || has(typed, extensions)) {
            chosen(typed);
            return;
        }
        boost::filesystem::path named = typed;
        named += extensions.front();
        boost::system::error_code error;
        if (!boost::filesystem::exists(named, error)) {
            chosen(named);
            return;
        }
        parts.prompt->open("Replace " + named.filename().string() + "?", {
            { "Replace", [chosen, named]() { chosen(named); } },
            { "Cancel", {} }
        }, {});
    });
}

/**
 **/
void FileChoice::ask(const v3d::ui::shell::FileDialog::Request& request, const Chosen& chosen) const {
    const Parts parts = parts_;
    if (!parts.dialog) {
        std::ignore = parts.reporter.refuse("No file can be chosen: the editor has no window");
        return;
    }
    const std::expected<void, v3d::type::Failure> shown = parts.dialog->open(request, [parts, chosen](const v3d::ui::shell::FileDialog::Answer& answer) {
        if (!answer) {
            std::ignore = parts.reporter.refuse("No file was chosen: " + answer.error().describe());
        } else if (*answer) {
            chosen(**answer);
        }
    });
    if (!shown) {
        std::ignore = parts.reporter.refuse("No file can be chosen: " + shown.error().describe());
    }
}

};  // namespace v3d::editor::app::project
