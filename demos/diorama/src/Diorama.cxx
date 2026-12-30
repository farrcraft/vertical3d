/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Diorama.h"

#include <api/asset/media/Loaders.h>
#include <api/audio/Play.h>
#include <api/audio/Player.h>
#include <api/ecs/component/Mixer.h>
#include <api/engine/Engine.h>
#include <api/engine/IsometricController.h>
#include <api/input/MouseState.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Isometric.h>
#include <api/type/camera/Profile.h>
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
    shell_(this, { .menu = true, .statistics = "diorama::toggleStatistics" }), controller_(&orbit_, *this) {
    // the cat is drawn between two steps of its clip
    interpolate<v3d::ecs::component::Mixer>();
}

/**
 **/
std::expected<void, v3d::type::Failure> Diorama::start() {
    window()->caption("Diorama");
    v3d::asset::media::registerLoaders(*assets(), logger());

    // a player that did not open stays silent, and the diorama runs without sound
    sound_ = boost::make_shared<v3d::audio::Player>(logger(), dispatcher());
    if (const std::expected<void, v3d::type::Failure> opened = sound_->open(*assets(), document(v3d::audio::Player::DOCUMENT)); !opened) {
        logger()->get()->warn("No sound: {}", opened.error().describe());
    }

    if (std::expected<void, v3d::type::Failure> started = shell_.start(); !started) {
        return started;
    }

    orbit_.start(v3d::type::camera::Isometric::DIAGONAL_START);
    orbit_.zoom(START_ZOOM);

    renderer_ = boost::make_shared<Renderer>(logger(), &shell_);
    if (std::expected<void, v3d::type::Failure> started = renderer_->start(window(), assets()); !started) {
        return started;
    }
    if (std::expected<void, v3d::type::Failure> placed = renderer_->place(&registry(), layout()); !placed) {
        return placed;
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
    // the wheel is read here rather than through a command, so the pause is checked here
    const v3d::input::MouseState* pointer = mouse();
    if (pointer != nullptr && !paused()) {
        controller_.wheel(pointer->wheel());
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
    controller_.simulate(step);
    v3d::ecs::component::advance(registry(), step);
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
    if (sound_) {
        // the engine quits SDL as soon as release() returns, and the player's tracks have to go
        // before the audio subsystem does
        sound_->shutdown();
    }
    // the shell waits for the device, and the screen draws through the renderer, so it goes first
    shell_.release();
    if (renderer_) {
        // the device has to be idle before the window it presents to is destroyed
        renderer_->shutdown();
    }
    return true;
}

};  // namespace diorama
