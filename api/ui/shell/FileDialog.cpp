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
 * What a dialog for several files was asked with, and its reply.
 **/
using AskedSeveral = std::pair<internal::PlatformRequest, FileDialog::AnsweredSeveral>;

/**
 * Give SDL's form of a request its filters. They point into it, so it is not moved afterwards.
 **/
void filter(const FileDialog::Request& request, internal::PlatformRequest* asked) {
    for (const FileDialog::Filter& filter : request.filters) {
        asked->names.push_back(filter.name);
        asked->patterns.push_back(FileDialog::pattern(filter.extensions));
    }
    for (std::size_t i = 0; i < asked->names.size(); i++) {
        asked->filters.push_back({ .name = asked->names[i].c_str(), .pattern = asked->patterns[i].c_str() });
    }
}

/**
 * Put one of SDL's dialogs up over a window.
 **/
void showPlatform(SDL_Window* window, const FileDialog::Request& request, const FileDialog::Answered& reply) {
    auto asked = std::make_unique<internal::PlatformRequest>();
    filter(request, asked.get());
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

/**
 * Put SDL's dialog for several files up over a window.
 **/
void showSeveral(SDL_Window* window, const FileDialog::Request& request, const FileDialog::AnsweredSeveral& reply) {
    auto asked = std::make_unique<AskedSeveral>();
    filter(request, &asked->first);
    asked->second = reply;

    const auto answer = [](void* data, const char* const* files, int /*filter*/) {
        const std::unique_ptr<AskedSeveral> held(static_cast<AskedSeveral*>(data));
        if (files == nullptr) {
            held->second(v3d::type::fail(std::string("the file dialog failed: ") + SDL_GetError()));
            return;
        }
        std::vector<boost::filesystem::path> chosen;
        for (const char* const* file = files; *file != nullptr; file++) {
            chosen.emplace_back(*file);
        }
        held->second(chosen.empty() ? std::nullopt : std::optional(chosen));
    };

    const std::string location = FileDialog::start(request.location);
    const char* const from = location.empty() ? nullptr : location.c_str();
    const int count = static_cast<int>(asked->first.filters.size());
    const SDL_DialogFileFilter* const filters = asked->first.filters.empty() ? nullptr : asked->first.filters.data();
    // the callback takes it back, on whichever thread it is called from
    SDL_ShowOpenFileDialog(answer, asked.release(), window, filters, count, from, true);
}

};  // namespace

/**
 **/
FileDialog::FileDialog(const boost::shared_ptr<v3d::window::Window>& window) :
    window_(window) {
    if (window) {
        show_ = [window](const Request& request, const Answered& reply) { showPlatform(window->sdl(), request, reply); };
        several_ = [window](const Request& request, const AnsweredSeveral& reply) { showSeveral(window->sdl(), request, reply); };
    }
}

/**
 **/
FileDialog::FileDialog(const Show& show, const ShowSeveral& several) :
    show_(show),
    several_(several) {
}

/**
 **/
std::expected<FileDialog::AnsweredSeveral, v3d::type::Failure> FileDialog::wait(bool able, const AnsweredSeveral& answered) {
    if (!able || (window_ && !window_->created())) {
        return v3d::type::fail("there is no window to open a file dialog over");
    }
    if (mailbox_) {
        return v3d::type::fail("a file dialog is open already");
    }
    answered_ = answered;
    mailbox_ = boost::make_shared<Mailbox>();
    return [mailbox = mailbox_](const Several& answer) {
        const std::scoped_lock lock(mailbox->guard);
        mailbox->answer = answer;
    };
}

/**
 **/
std::expected<void, v3d::type::Failure> FileDialog::open(const Request& request, const Answered& answered) {
    // one path waits as a list of one
    return wait(static_cast<bool>(show_), [answered](const Several& several) {
        if (answered) {
            answered(several.transform([](const std::optional<std::vector<boost::filesystem::path>>& chosen) {
                return chosen ? std::optional(chosen->front()) : std::nullopt;
            }));
        }
    }).transform([this, &request](const AnsweredSeveral& reply) {
        show_(request, [reply](const Answer& answer) {
            reply(answer.transform([](const std::optional<boost::filesystem::path>& chosen) {
                return chosen ? std::optional(std::vector<boost::filesystem::path>{ *chosen }) : std::nullopt;
            }));
        });
    });
}

/**
 **/
std::expected<void, v3d::type::Failure> FileDialog::openSeveral(const Request& request, const AnsweredSeveral& answered) {
    if (request.mode != Mode::Open) {
        return v3d::type::fail("several files are only chosen to open");
    }
    return wait(static_cast<bool>(several_), answered).transform([this, &request](const AnsweredSeveral& reply) { several_(request, reply); });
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
    std::optional<Several> answer;
    {
        const std::scoped_lock lock(mailbox_->guard);
        answer = std::move(mailbox_->answer);
    }
    if (!answer) {
        return false;
    }
    // cleared before the call, which may open another dialog
    mailbox_.reset();
    const AnsweredSeveral answered = std::exchange(answered_, AnsweredSeveral());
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
