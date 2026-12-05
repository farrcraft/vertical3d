/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Window.h"

#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::window {

/**
 **/
Window::Window(const boost::shared_ptr<v3d::log::Logger>& logger) noexcept :
    window_(nullptr),
    width_(DEFAULT_WIDTH),
    height_(DEFAULT_HEIGHT),
    created_(false),
    logger_(logger) {
}

/**
**/
std::expected<void, v3d::type::Failure> Window::create(const glm::ivec2& size, SDL_WindowFlags presents) {
    if (size.x > 0) {
        width_ = size.x;
    }
    if (size.y > 0) {
        height_ = size.y;
    }

    logger_->get()->info("Creating window {} x {}", width_, height_);
    window_ = SDL_CreateWindow("Vertical3D", width_, height_, presents | SDL_WINDOW_RESIZABLE);
    if (window_ == nullptr) {
        return v3d::type::fail(std::string("the window could not be created: ") + SDL_GetError());
    }
    created_ = true;
    return {};
}

/**
 **/
bool Window::created() const noexcept {
    return created_;
}

/**
 **/
void Window::destroy() {
    for (SDL_Cursor*& made : pointers_) {
        if (made != nullptr) {
            SDL_DestroyCursor(made);
            made = nullptr;
        }
    }
    SDL_DestroyWindow(window_);
    window_ = nullptr;
    created_ = false;
}

/**
 **/
SDL_Window* Window::sdl() noexcept {
    return window_;
}

/**
 **/
std::uint32_t Window::id() const noexcept {
    return window_ != nullptr ? SDL_GetWindowID(window_) : 0;
}

/**
 **/
int Window::width() const noexcept {
    return width_;
}

/**
 **/
int Window::height() const noexcept {
    return height_;
}

/**
 **/
void Window::resize(const glm::ivec2& size) noexcept {
    width_ = size.x;
    height_ = size.y;
}

/**
 **/
void Window::request(const glm::ivec2& size) {
    if (window_ == nullptr || size.x <= 0 || size.y <= 0) {
        return;
    }
    SDL_SetWindowSize(window_, size.x, size.y);
}

/**
 **/
void Window::caption(const std::string_view& cap) {
    caption_ = cap;
    SDL_SetWindowTitle(window_, caption_.c_str());
}

/**
 **/
bool Window::icon(std::span<const Picture> sizes) {
    if (window_ == nullptr || sizes.empty()) {
        return false;
    }
    std::vector<SDL_Surface*> surfaces;
    for (const Picture& picture : sizes) {
        const std::size_t pitch = static_cast<std::size_t>(picture.side) * 4;
        if (picture.side == 0 || picture.rgba.size() != pitch * picture.side) {
            surfaces.push_back(nullptr);
            continue;
        }
        // SDL reads the pixels through a pointer that is not const, and setting the icon copies
        // them, so nothing writes to them
        surfaces.push_back(SDL_CreateSurfaceFrom(static_cast<int>(picture.side), static_cast<int>(picture.side), SDL_PIXELFORMAT_RGBA32,
            const_cast<unsigned char*>(picture.rgba.data()), static_cast<int>(pitch)));
    }
    bool made = std::ranges::find(surfaces, nullptr) == surfaces.end();
    if (made) {
        // the first size is the icon, and the others are the sizes the platform may pick instead
        for (std::size_t index = 1; index < surfaces.size(); index++) {
            made = made && SDL_AddSurfaceAlternateImage(surfaces.front(), surfaces[index]);
        }
        made = made && SDL_SetWindowIcon(window_, surfaces.front());
        if (!made) {
            logger_->get()->warn("The window's icon was not set: {}", SDL_GetError());
        }
    }
    for (SDL_Surface* surface : surfaces) {
        SDL_DestroySurface(surface);
    }
    return made;
}

/**
 **/
bool Window::focused() const {
    if (window_ == nullptr) {
        return false;
    }
    return (SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

float Window::displayScale() const {
    if (window_ == nullptr) {
        return 1.0F;
    }
    // SDL answers 0 when it cannot read the scale
    const float scale = SDL_GetWindowDisplayScale(window_);
    return scale > 0.0F ? scale : 1.0F;
}

/**
 **/
float Window::refreshRate() const {
    if (window_ == nullptr) {
        return 0.0F;
    }
    // SDL gives 0 for a display whose rate cannot be read
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
    return mode != nullptr && mode->refresh_rate > 0.0F ? mode->refresh_rate : 0.0F;
}

/**
 **/
std::expected<void, v3d::type::Failure> Window::fullscreen(bool on) {
    const std::string change = on ? "go" : "leave";
    if (window_ == nullptr) {
        return v3d::type::fail("the window could not " + change + " full screen, because it has not been created");
    }
    if (!SDL_SetWindowFullscreen(window_, on)) {
        return v3d::type::fail("the window could not " + change + " full screen: " + SDL_GetError());
    }
    return {};
}

/**
 **/
bool Window::fullscreen() const {
    if (window_ == nullptr) {
        return false;
    }
    return (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) != 0;
}

/**
 **/
bool Window::textInput(bool on) {
    if (window_ == nullptr) {
        return false;
    }
    const bool ok = on ? SDL_StartTextInput(window_) : SDL_StopTextInput(window_);
    if (!ok) {
        logger_->get()->warn("Text input could not be turned {}, so typing may not reach a ui: {}",
            on ? "on" : "off", SDL_GetError());
    }
    return ok;
}

/**
 **/
bool Window::textInput() const {
    return window_ != nullptr && SDL_TextInputActive(window_);
}

/**
 **/
bool Window::relativeMouse(bool on) {
    if (window_ == nullptr) {
        return false;
    }
    const bool ok = SDL_SetWindowRelativeMouseMode(window_, on);
    if (!ok) {
        logger_->get()->warn("Relative mouse mode could not be turned {}: {}", on ? "on" : "off", SDL_GetError());
    }
    return ok;
}

/**
 **/
bool Window::relativeMouse() const {
    return window_ != nullptr && SDL_GetWindowRelativeMouseMode(window_);
}

/**
 **/
void Window::cursor(bool state) {
    if (state) {
        SDL_ShowCursor();
    } else {
        SDL_HideCursor();
    }
}

/**
 **/
void Window::warpCursor(int x, int y) {
    SDL_WarpMouseInWindow(window_, static_cast<float>(x), static_cast<float>(y));
}

/**
 **/
void Window::pointer(Pointer shape) {
    if (shape == shape_) {
        return;
    }
    const std::size_t index = static_cast<std::size_t>(shape);
    if (pointers_.at(index) == nullptr) {
        pointers_.at(index) = SDL_CreateSystemCursor(systemCursor(shape));
        if (pointers_.at(index) == nullptr) {
            logger_->get()->warn("The pointer's shape could not be made: {}", SDL_GetError());
            return;
        }
    }
    if (SDL_SetCursor(pointers_.at(index))) {
        shape_ = shape;
    }
}

/**
 **/
Window::Pointer Window::pointer() const noexcept {
    return shape_;
}

SDL_SystemCursor Window::systemCursor(Window::Pointer shape) noexcept {
    switch (shape) {
    case Window::Pointer::Columns:
        return SDL_SYSTEM_CURSOR_EW_RESIZE;
    case Window::Pointer::Rows:
        return SDL_SYSTEM_CURSOR_NS_RESIZE;
    case Window::Pointer::Arrow:
        break;
    }
    return SDL_SYSTEM_CURSOR_DEFAULT;
}

};  // namespace v3d::window
