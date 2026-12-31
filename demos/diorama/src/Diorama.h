/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/audio/Player.h>
#include <api/engine/Engine.h>
#include <api/engine/IsometricController.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/type/camera/Isometric.h>
#include <demos/diorama/src/Renderer.h>
#include <demos/diorama/src/Village.h>

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace diorama {

/**
 * The diorama: a village of glTF models drawn lit, with a shadow map, under a sun that goes
 * around the sky, and a cat that plays its clip. The camera is an isometric orbit the player
 * turns, pans and zooms, and the well plays a looping voice placed where it stands, heard from the
 * camera.
 *
 * The village is drawn into an sRGB target, or into a floating-point one shown at an exposure, as
 * the player chooses. The choice is kept in the player's settings.
 *
 * The menu pauses the game: the sun and the cat stand still, and the camera neither turns, pans
 * nor zooms. The well plays on behind it.
 **/
class Diorama final : public v3d::engine::Engine {
 public:
    explicit Diorama(const std::string& appPath);

    /**
     * Zoom by what the wheel turned, and hear the well from where the camera now is.
     **/
    bool tick(unsigned int delta) override;

    /**
     * Pan and zoom by what is held, and move the cat and the sun on.
     **/
    bool simulate(float step) override;

    std::expected<void, v3d::type::Failure> render() override;

    /**
     * @return how the village's light is shown
     **/
    const Village::Display& display() const noexcept;

 protected:
    /**
     * Open the audio device, build the ui and the renderer, stand the village up, and start the
     * well's voice.
     *
     * @return why not, when a model cannot be loaded or the ui document does not load
     **/
    std::expected<void, v3d::type::Failure> start() override;

    bool release() override;

 private:
    /** The settings the display is kept under. **/
    static constexpr const char* FLOAT_SCENE = "floatScene";
    static constexpr const char* EXPOSURE = "exposure";

    /** How far one press moves the exposure, and how far it goes either side of 0, in stops. **/
    static constexpr float EXPOSURE_STEP = 0.5F;
    static constexpr float EXPOSURE_LIMIT = 8.0F;

    /** The clip the well plays, as sounds.json files it. **/
    static constexpr const char* WELL_CLIP = "well";

    /** Where the voice sits above the well's base: at the water. **/
    static constexpr glm::vec3 WATER{0.0F, 0.6F, 0.0F};

    /** How long the well's voice takes to fade up, in milliseconds. **/
    static constexpr int FADE_IN = 1000;

    /** The orthographic half height the camera starts at, which shows the whole village. **/
    static constexpr float START_ZOOM = 8.0F;

    /**
     * Read how the player last had the village shown. An sRGB scene is the default.
     **/
    void recall();

    /**
     * Show the village another way, and keep the choice in the player's settings.
     **/
    void show(const Village::Display& display);

    /**
     * Move the exposure by some stops. An sRGB scene has none, so its display is left alone.
     **/
    void expose(float stops);

    // the ui, the menu, the screen and the statistics overlay
    v3d::shell::Shell shell_;
    boost::shared_ptr<v3d::audio::Player> sound_;
    v3d::type::camera::Isometric orbit_;
    // declared after orbit_, which it drives
    v3d::engine::IsometricController controller_;
    boost::shared_ptr<Renderer> renderer_;
    Village::Display display_;
    float time_ = 0.0F;  /**< seconds into the sun's day **/
};

};  // namespace diorama
