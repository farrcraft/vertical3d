/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Manager.h>
#include <api/log/Logger.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/ui/shell/Screen.h>
#include <api/window/Window.h>
#include <demos/diorama/src/Layout.h>
#include <demos/diorama/src/Village.h>

#include <expected>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>

namespace diorama {

/**
 * Everything the diorama draws: the village, graded into the window's colour pass, and the shell's
 * menu and statistics over it.
 *
 * The village's scene is built at the first frame, when the window's size is known, and replaced in
 * size whenever the window changes.
 **/
class Renderer final {
 public:
    /**
     * @param shell the app's shell, which builds its screen over this renderer's engine. It
     *        outlives the renderer
     **/
    Renderer(const boost::shared_ptr<v3d::log::Logger>& logger, v3d::shell::Shell* shell);

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    /**
     * Build the engine for the window, the shell's screen over it, and the village with no
     * models in it.
     *
     * @return why the engine could not be built
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> start(const boost::shared_ptr<v3d::window::Window>& window,
        const boost::shared_ptr<v3d::asset::Manager>& assets);

    /**
     * Stand the village's models up, as Village::place() does.
     *
     * @return why a model could not be loaded
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> place(entt::registry* registry, const std::vector<Placement>& placements);

    /**
     * Build the frame and present it.
     *
     * @param moment the camera, the sun and how far the frame is between two steps
     * @param display how the village's light is shown
     * @return why the frame could not be drawn
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> draw(const Village::Moment& moment, const Village::Display& display,
        const entt::registry& registry);

    /**
     * @return the camera the last frame was drawn through, which the listener follows. It is
     *         called only once start() has succeeded
     **/
    const v3d::type::camera::Camera& camera() const noexcept;

    /**
     * Release the village and the window renderer, before the window the device draws to goes
     * away. Called after the shell's release(), which waits for every frame in flight.
     **/
    void shutdown();

 private:
    boost::shared_ptr<v3d::log::Logger> logger_;
    v3d::shell::Shell* shell_;
    v3d::render::realtime::WindowRenderer engine_;
    // built on engine_'s context, and released before it
    boost::shared_ptr<Village> village_;
    // the shell's screen, built over engine_
    v3d::ui::shell::Screen* screen_ = nullptr;
};

};  // namespace diorama
