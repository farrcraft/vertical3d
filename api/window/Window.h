/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>

#include <glm/vec2.hpp>

#include <boost/shared_ptr.hpp>

/**
 * The OS window and its platform calls: size, focus, full screen, text input and the mouse. It uses
 * no graphics API.
 **/
namespace v3d::window {
/**
 * An OS window, and the platform calls that act on it: its size, caption, icon, focus, full
 * screen, text input, the mouse and the pointer's shape.
 *
 * The window holds nothing of a graphics API. A renderer names the flags it needs a window made
 * with, and whoever creates the window passes them to create(). The renderer makes the surface it
 * presents to from sdl(), and has to be released before the window is destroyed.
 **/
class Window final {
 public:
    /**
     * The shapes the pointer takes over the window.
     **/
    enum class Pointer : std::uint8_t {
        Arrow,     /**< the platform's ordinary pointer **/
        Columns,   /**< resizing from side to side, as over a divider between columns **/
        Rows       /**< resizing up and down, as over a divider between rows **/
    };

    /**
     * @param logger
     **/
    explicit Window(const boost::shared_ptr<v3d::log::Logger>& logger) noexcept;

    /**
     * Create the window, resizable.
     *
     * @param size the size to open at. A side of 0 or less keeps the default.
     * @param presents the flags the renderer that presents to the window needs it made with, or
     *        0 for a window nothing presents to through a graphics API
     * @return SDL's reason when the window could not be made, as when SDL cannot load the
     *         graphics API a flag asks for
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> create(const glm::ivec2& size, SDL_WindowFlags presents);

    /**
     * @return whether create() has succeeded and destroy() has not been called since
     **/
    bool created() const noexcept;

    /**
     * Destroy the window. Anything that presents to it has to be released first.
     **/
    void destroy();

    /**
     * @return the SDL window, or null before create() and after destroy()
     **/
    SDL_Window* sdl() noexcept;

    /**
     * @return the platform's id for the window, which every window event and mouse event
     *         carries, or 0 before create() and after destroy()
     **/
    std::uint32_t id() const noexcept;

    /**
     * Record a size the window has already been given.
     *
     * The loop calls this when SDL reports a resize that has already happened. It updates
     * what width() and height() report and does not change the window. To ask for a new
     * size, call request().
     **/
    void resize(const glm::ivec2& size) noexcept;

    /**
     * Ask the window to become a size, for example to restore a remembered one.
     *
     * The recorded size is not written here. SDL responds with a resize event and the loop
     * calls resize() with it, so a size the window manager refused or adjusted is never
     * reported as the window's size.
     **/
    void request(const glm::ivec2& size);

    /**
     **/
    int width() const noexcept;

    /**
     **/
    int height() const noexcept;

    /**
     * Set the window caption.
     * @param cap the new window caption
     **/
    void caption(const std::string_view& cap);

    /**
     * One size of a window's icon: its side in pixels, and its pixels as four bytes each, red,
     * green, blue and alpha, row by row from the top.
     **/
    struct Picture final {
        unsigned int side = 0;
        std::span<const unsigned char> rgba;
    };

    /**
     * Set the icon the title bar and the taskbar show. The platform picks the size nearest what
     * it draws, so an icon is given at several. The pictures are copied.
     *
     * @param sizes the icon at each size, which is square and holds side by side by 4 bytes
     * @return whether the platform took it; false for a window not yet created, no sizes, or a
     *         picture that does not hold its side's bytes
     **/
    bool icon(std::span<const Picture> sizes);

    /**
     * Whether the window has keyboard focus.
     *
     * An app that steers with the pointer checks this, so that a move made over whatever
     * the player alt tabbed to does not turn the view.
     *
     * @return false when the window is not the one being typed into, and while there is
     *         no window at all
     **/
    bool focused() const;

    /**
     * How much larger than its pixel size a ui is drawn on the monitor the window is on, to look
     * the size it was designed at: 1 at 100%, 1.5 at 150%.
     *
     * @return the scale, and 1 while there is no window or the scale cannot be read
     **/
    float displayScale() const;

    /**
     * How many times a second the monitor the window is on shows a new picture.
     *
     * @return the rate in hertz, or 0 while there is no window or the rate cannot be read
     **/
    float refreshRate() const;

    /**
     * Fill the display the window is on, or go back to a window.
     *
     * The display keeps its own mode, so the change is a resize as far as the swapchain is
     * concerned, and arrives as one.
     * @return why not: the window does not exist, or SDL refused, with SDL's reason
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> fullscreen(bool on);

    /**
     **/
    bool fullscreen() const;

    /**
     * Start or stop the platform composing text. SDL_EVENT_TEXT_INPUT arrives only while
     * it is on.
     *
     * SDL3 sends no text events until text input is started, so a ui text box would
     * otherwise receive the keys and never the characters. It is off when the window is
     * created, and is turned on only while something that takes typing is focused. Starting
     * it raises an on screen keyboard where the platform has one, and stopping it lowers it.
     *
     * ui::shell::Keyboard tracks the focus and calls this, so an app that routes its
     * keyboard through it does not call this itself.
     *
     * @param on whether to compose
     * @return whether the platform accepted the change; false for a window not yet created
     **/
    bool textInput(bool on);

    /**
     * @return whether the platform is composing text
     **/
    bool textInput() const;

    /**
     * Put the mouse in relative mode, or take it out.
     *
     * In relative mode the cursor is hidden and held in the window, and a motion event's
     * motion() is how far the mouse moved however near an edge it is, which mouselook
     * reads. The platform releases the mouse while the window is not focused and captures
     * it again on focus. An app therefore turns the mode off only for its own reasons, such
     * as a menu that needs a pointer.
     *
     * @param on whether to enter relative mode
     * @return whether the platform accepted the change; false for a window not yet created
     **/
    bool relativeMouse(bool on);

    /**
     * @return whether the mouse is in relative mode for this window
     **/
    bool relativeMouse() const;

    /**
     * Toggle mouse cursor visibility
     * @param state whether to enable or disable
     **/
    static void cursor(bool state);

    /**
     * Move the mouse cursor to a new position in the window
     **/
    void warpCursor(int x, int y);

    /**
     * Show the pointer in a shape, which lasts until another is asked for. A shape the platform
     * cannot make leaves the pointer as it was.
     **/
    void pointer(Pointer shape);

    /**
     * @return the shape last asked for
     **/
    Pointer pointer() const noexcept;

 private:
    // the size a window reports before it is created
    static constexpr int DEFAULT_WIDTH = 300;
    static constexpr int DEFAULT_HEIGHT = 200;

    /**
     * @return the platform's cursor for a shape
     **/
    static SDL_SystemCursor systemCursor(Window::Pointer shape) noexcept;

    // one per shape, made the first time the shape is asked for and freed with the window
    std::array<SDL_Cursor*, 3> pointers_{};
    Pointer shape_ = Pointer::Arrow;
    SDL_Window* window_;
    std::string caption_;
    int width_;
    int height_;
    bool created_;
    boost::shared_ptr<v3d::log::Logger> logger_;
};

};  // namespace v3d::window
