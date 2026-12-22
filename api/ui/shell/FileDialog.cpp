/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FileDialog.h"

#include <api/type/Failure.h>
#include <api/ui/shell/internal/PlatformRequest.h>
#include <api/window/Window.h>

#include <SDL3/SDL.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::ui::shell {

namespace {

/**
 * Put one of SDL's dialogs up over a window.
 **/
void showPlatform(SDL_Window* window, const FileDialog::Request& request, const FileDialog::Answered& reply) {
    auto asked = std::make_unique<internal::PlatformRequest>();
    for (const FileDialog::Filter& filter : request.filters) {
        asked->names.push_back(filter.name);
        asked->patterns.push_back(FileDialog::pattern(filter.extensions));
    }
    for (std::size_t i = 0; i < asked->names.size(); i++) {
        asked->filters.push_back({ .name = asked->names[i].c_str(), .pattern = asked->patterns[i].c_str() });
    }
    asked->reply = reply;

    const auto answer = [](void* data, const char* const* files, int /*filter*/) {
        const std::unique_ptr<internal::PlatformRequest> held(static_cast<internal::PlatformRequest*>(data));
        if (files == nullptr) {
            held->reply(v3d::type::fail(std::string("the file dialog failed: ") + SDL_GetError()));
        } else if (*files == nullptr) {
            held->reply(std::optional<boost::filesystem::path>());
        } else {
            held->reply(std::optional<boost::filesystem::path>(*files));
        }
    };

    const std::string location = FileDialog::start(request.location);
    const char* const from = location.empty() ? nullptr : location.c_str();
    const int count = static_cast<int>(asked->filters.size());
    const SDL_DialogFileFilter* const filters = asked->filters.empty() ? nullptr : asked->filters.data();
    // the callback takes it back, on whichever thread it is called from
    internal::PlatformRequest* const handed = asked.release();
    if (request.mode == FileDialog::Mode::Save) {
        SDL_ShowSaveFileDialog(answer, handed, window, filters, count, from);
    } else {
        SDL_ShowOpenFileDialog(answer, handed, window, filters, count, from, false);
    }
}

};  // namespace

/**
 **/
FileDialog::FileDialog(const boost::shared_ptr<v3d::window::Window>& window) :
    window_(window) {
    if (window) {
        show_ = [window](const Request& request, const Answered& reply) { showPlatform(window->sdl(), request, reply); };
    }
}

/**
 **/
FileDialog::FileDialog(const Show& show) :
    show_(show) {
}

/**
 **/
std::expected<void, v3d::type::Failure> FileDialog::open(const Request& request, const Answered& answered) {
    if (!show_ || (window_ && !window_->created())) {
        return v3d::type::fail("there is no window to open a file dialog over");
    }
    if (mailbox_) {
        return v3d::type::fail("a file dialog is open already");
    }
    answered_ = answered;
    mailbox_ = boost::make_shared<Mailbox>();
    show_(request, [mailbox = mailbox_](const Answer& answer) {
        const std::scoped_lock lock(mailbox->guard);
        mailbox->answer = answer;
    });
    return {};
}

/**
 **/
bool FileDialog::waiting() const noexcept {
    return mailbox_ != nullptr;
}

/**
 **/
bool FileDialog::update() {
    if (!mailbox_) {
        return false;
    }
    std::optional<Answer> answer;
    {
        const std::scoped_lock lock(mailbox_->guard);
        answer = std::move(mailbox_->answer);
    }
    if (!answer) {
        return false;
    }
    // cleared before the call, which may open another dialog
    mailbox_.reset();
    const Answered answered = std::exchange(answered_, Answered());
    if (answered) {
        answered(*answer);
    }
    return true;
}

/**
 **/
std::string FileDialog::pattern(const std::vector<std::string>& extensions) {
    std::string joined;
    for (const std::string& extension : extensions) {
        if (!joined.empty()) {
            joined += ';';
        }
        joined += extension.starts_with('.') ? extension.substr(1) : extension;
    }
    return joined.empty() ? "*" : joined;
}

/**
 **/
std::string FileDialog::start(const boost::filesystem::path& location) {
    if (location.empty()) {
        return {};
    }
    boost::system::error_code error;
    std::string from = boost::filesystem::absolute(location).make_preferred().string();
    const char separator = static_cast<char>(boost::filesystem::path::preferred_separator);
    if (!from.ends_with(separator) && boost::filesystem::is_directory(location, error)) {
        from += separator;
    }
    return from;
}

};  // namespace v3d::ui::shell
