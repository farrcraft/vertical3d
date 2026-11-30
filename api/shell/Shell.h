/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Engine.h>
#include <api/event/kind/DisplayScale.h>
#include <api/type/Failure.h>
#include <api/ui/Interface.h>
#include <api/ui/shell/GameMenu.h>
#include <api/ui/shell/Screen.h>
#include <api/ui/shell/StatisticsOverlay.h>

#include <cstdint>
#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>

namespace v3d::render::realtime {
class WindowRenderer;
};  // namespace v3d::render::realtime

namespace v3d::render::realtime::frame {
class Pass;
};  // namespace v3d::render::realtime::frame

/**
 * What every app builds around its own code: the ui and its document, the screen, the pause menu
 * and the statistics overlay.
 **/
namespace v3d::shell {

/**
 * What every app builds around its own code: the ui and its document, the screen its text and
 * ui are drawn on, the pause menu, and the statistics overlay with the command that shows it.
 *
 * An app holds one, built in its constructor, and makes these calls on it:
 *
 * - The constructor declares the commands, so it runs in the app's constructor, before the
 *   engine reads the bindings that send them. The menu's commands run while the game is paused.
 * - start(), in the app's start(), builds the ui from the "ui" config document and the menu.
 *   The menu pauses the engine as it opens and resumes it as it closes.
 * - present(), once the app's renderer exists, builds the screen over it.
 * - begin() and end() open and close each frame the app's renderer draws. Between them the app
 *   draws its game, and end() draws the ui over it and renders the frame.
 * - release(), in the app's release(), waits for the device to finish every frame and drops
 *   what draws through the renderer. It runs before the app releases its renderer, which may
 *   then release what it drew with at once.
 *
 * Each part is an option, and a part not asked for is not built.
 *
 * The shell holds the address of its own members in the commands it declares, so it cannot be
 * copied or moved.
 **/
class Shell final {
 public:
    /**
     * Which parts of the shell an app has, and the theme it is drawn in.
     **/
    struct Options final {
        /**
         * Put up the menu the ui document names under GameMenu's default names, which pauses
         * the engine while it is up.
         **/
        bool menu { true };
        /** The command that shows and hides the statistics overlay, or empty for none. **/
        std::string statistics;
        /**
         * The document whose themes go beneath the ui document's own, so the ui document names
         * only what it changes. Defaults to the game theme, and empty puts nothing beneath.
         **/
        std::string theme { gameTheme };
    };

    /**
     * The theme every game's shell is drawn in, which a game's own theme is put over.
     **/
    static const char* const gameTheme;

    /**
     * The screen a game's shell is drawn on: body text 26 pixels high in a window 1080 high,
     * scaled with the window's height.
     **/
    static v3d::ui::shell::Screen::Options game();

    /**
     * @param engine the app the shell serves, which outlives it
     * @param options copied. The constructor declares the menu's commands and the statistics
     *        command
     **/
    Shell(v3d::engine::Engine* engine, const Options& options);

    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;
    Shell(Shell&&) = delete;
    Shell& operator=(Shell&&) = delete;
    ~Shell() = default;

    /**
     * Build the ui, load the "ui" config document into it with Options::theme beneath it, and
     * build the menu. An app with no ui document has a ui with nothing in it but that theme.
     *
     * The menu pauses the engine as it opens and resumes it as it closes, and calls suspend
     * after each.
     *
     * @param suspend what else the game does as the menu opens and closes, such as handing back
     *        the pointer or pausing its sound. Unused without the menu
     * @return why the ui document or the theme beneath it does not load, naming which
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> start(const v3d::ui::shell::GameMenu::Suspend& suspend = v3d::ui::shell::GameMenu::Suspend());

    /**
     * Build the screen over the app's renderer, which outlives it until release().
     *
     * @param renderer the app's renderer, which the screen draws through
     * @param options how the screen draws text, and which of its parts it builds
     **/
    void present(v3d::render::realtime::WindowRenderer* renderer, const v3d::ui::shell::Screen::Options& options);

    /**
     * Open a frame on the screen: begin the renderer's frame, and size the canvas to the window.
     * An app draws its game only when this returns true, and then closes the frame with end().
     *
     * @return false when the frame is skipped, as for a minimised window, or when there is no
     *         screen. Or why the frame could not begin
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> begin();

    /**
     * Close the frame begin() opened: draw the ui, and the statistics over it, into the screen's
     * canvas, submit the canvas, and render the frame.
     *
     * @param pass the pass the canvas is submitted to, or null for the renderer's colour pass
     * @param layer the layer the canvas is drawn at in a pass that sorts
     * @param sample what the overlay shows, as draw() takes it
     * @return why the frame could not be rendered
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> end(v3d::render::realtime::frame::Pass* pass, uint16_t layer,
        const v3d::ui::shell::StatisticsOverlay::Sample& sample);
    [[nodiscard]] std::expected<void, v3d::type::Failure> end();

    /**
     * Wait for the device to finish every frame, then drop the screen, the menu and the ui.
     * Called before the app releases its renderer.
     **/
    void release();

    /**
     * @return the ui, or null before start()
     **/
    const boost::shared_ptr<v3d::ui::Interface>& ui() const noexcept;

    /**
     * @return the menu, or null before start() and without Options::menu
     **/
    const boost::shared_ptr<v3d::ui::shell::GameMenu>& menu() const noexcept;

    /**
     * @return the screen, or null before present()
     **/
    v3d::ui::shell::Screen* screen() noexcept;

    /**
     * What the loop measured, for the statistics overlay: the frame's times and steps, and a
     * span for each scope the app measured.
     **/
    v3d::ui::shell::StatisticsOverlay::Sample sample() const;

    /**
     * Draw the ui, and the statistics over it, into the screen's canvas.
     *
     * @param sample what the overlay shows. An app that adds spans of its own, such as the
     *        device's pass times, adds them to sample() and passes the result
     **/
    void draw(const v3d::ui::shell::StatisticsOverlay::Sample& sample);
    void draw();

 private:
    /**
     * Give the screen the monitor's new scale.
     **/
    void rescale(const v3d::event::kind::DisplayScale& event);

    /**
     * The height of a game's body text in a window Screen::referenceHeight high.
     **/
    static constexpr float bodySize = 26.0F;

    v3d::engine::Engine* engine_;
    Options options_;
    // what present() built the screen over, which outlives the shell until release()
    v3d::render::realtime::WindowRenderer* renderer_ = nullptr;
    boost::shared_ptr<v3d::ui::Interface> ui_;
    boost::shared_ptr<v3d::ui::shell::GameMenu> menu_;
    boost::shared_ptr<v3d::ui::shell::Screen> screen_;
    // connected while there is a screen. A shell does not outlive its engine's dispatcher
    entt::scoped_connection scaled_;
};

};  // namespace v3d::shell
