/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Diorama.h"

#include <api/audio/Loaders.h>
#include <api/audio/Play.h>
#include <api/audio/Player.h>
#include <api/engine/Engine.h>
#include <api/engine/IsometricController.h>
#include <api/input/MouseState.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Isometric.h>
#include <api/type/camera/Profile.h>
#include <api/ui/shell/GameMenu.h>
#include <api/window/Window.h>
#include <demos/diorama/src/Layout.h>
#include <demos/diorama/src/Renderer.h>

#include <expected>
#include <string>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <glm/vec3.hpp>

namespace diorama {

/**
 **/
Diorama::Diorama(const std::string& appPath) :
    v3d::engine::Engine(appPath),
    shell_(this, { .menu = true, .statistics = "diorama::toggleStatistics" }) {
    // the pans and zooms are read while held, and the rotates reach the controller through the
    // dispatcher, so each is registered with no handler of its own
    const v3d::engine::IsometricController::Commands camera;
    for (const std::string& command : { camera.rotateLeft, camera.rotateRight, camera.panUp, camera.panDown,
        camera.panLeft, camera.panRight, camera.zoomIn, camera.zoomOut }) {
        commands().addHeld(command);
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Diorama::start() {
    window()->caption("Diorama");

    sound_ = boost::make_shared<v3d::audio::Player>(logger(), dispatcher());
    v3d::audio::registerLoaders(*assets(), logger());
    // a player with no device stays silent, and the diorama runs without sound
    if (const std::expected<void, v3d::type::Failure> opened = sound_->initialize(); !opened) {
        logger()->get()->warn("{}, so the diorama is silent", opened.error().describe());
    }
    if (const boost::json::object* sounds = document(v3d::audio::Player::DOCUMENT)) {
        if (const std::expected<void, v3d::type::Failure> loaded = sound_->load(*sounds, *assets()); !loaded) {
            logger()->get()->warn("{}", loaded.error().describe());
        }
    }

    const v3d::ui::shell::GameMenu::Suspend pause = [this](bool suspended) { paused_ = suspended; };
    if (!shell_.start(pause)) {
        // the shell logs its own reason
        return v3d::type::fail("the shell did not start");
    }

    orbit_.start(v3d::type::camera::Isometric::DIAGONAL_START);
    orbit_.zoom(START_ZOOM);
    controller_ = boost::make_shared<v3d::engine::IsometricController>(&orbit_, *this);

    renderer_ = boost::make_shared<Renderer>(logger(), &shell_);
    if (std::expected<void, v3d::type::Failure> started = renderer_->start(window(), assets()); !started) {
        return started;
    }
    if (!renderer_->place(&registry(), layout())) {
        // the renderer logs the model it could not load
        return v3d::type::fail("the diorama's scene could not be placed");
    }

    v3d::audio::Play how;
    how.bus = "ambience";
    how.loops = -1;
    how.fadeInMs = FADE_IN;
    how.position = WELL + WATER;
    if (sound_->play(WELL_CLIP, how) == v3d::audio::Voice::None) {
        // a device that did not open has already said so, and the diorama runs silent
        logger()->get()->warn("the well is silent");
    }
    return {};
}

/**
 **/
bool Diorama::tick(unsigned int delta) {
    if (!v3d::engine::Engine::tick(delta)) {
        return false;
    }
    const v3d::input::MouseState* pointer = mouse();
    if (pointer != nullptr && !paused_) {
        controller_->wheel(pointer->wheel());
    }
    // the camera of the last frame drawn, which is at most a frame behind
    const v3d::type::camera::Profile& view = renderer_->camera().profile();
    sound_->listener({.position = view.eye(), .forward = view.direction(), .up = view.up(), .right = view.right()});
    return true;
}

/**
 **/
bool Diorama::simulate(float step) {
    if (!v3d::engine::Engine::simulate(step)) {
        return false;
    }
    if (paused_) {
        return true;
    }
    controller_->simulate(step);
    time_ += step;
    if (time_ >= DAY) {
        time_ -= DAY;
    }
    return true;
}

/**
 **/
std::expected<void, v3d::type::Failure> Diorama::render() {
    return renderer_->draw(orbit_, sunlight(time_), alpha(), registry());
}

/**
 **/
bool Diorama::release() {
    controller_.reset();
    if (sound_) {
        // the engine quits SDL as soon as release() returns, and the player's tracks have to go
        // before the audio subsystem does
        sound_->shutdown();
    }
    // the screen draws through the renderer, so it goes first
    shell_.release();
    if (renderer_) {
        // the device has to be idle before the window it presents to is destroyed
        renderer_->shutdown();
    }
    return true;
}

};  // namespace diorama
