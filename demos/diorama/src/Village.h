/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Manager.h>
#include <api/font/text/Paragraph.h>
#include <api/font/text/shaping/Cache.h>
#include <api/log/Logger.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/lighting/ShadowBounds.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/ui/paint/CurveText.h>
#include <demos/diorama/src/Layout.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace diorama {

/**
 * The village as it is drawn: its models through a lit scene with a shadow map, and a sign standing
 * over the well. It draws into a pass it is given, and needs a device and no window.
 *
 * The sign's words are drawn from their curves, standing in the world above the well and turned
 * to face the camera, so they are sharp from every side and at every zoom. A house in front of
 * the sign hides it.
 *
 * The shadow map is fitted once, around the casters place() stood up, because none of them leaves
 * its place. The cat moves where it stands, and the fit's margin covers how far its poses reach.
 **/
class Village final {
 public:
    /**
     * How the village's light is brought to the screen.
     **/
    struct Display final {
        /** whether the scene keeps light above white, and is shown through the tone map **/
        bool floating = false;
        /** the scene's exposure in stops, which only a scene that keeps its light is shown at **/
        float exposure = 0.0F;
    };

    /**
     * What one frame of the village is drawn from.
     **/
    struct Moment final {
        /** where the camera is **/
        v3d::type::camera::Isometric orbit;
        /** the direction towards the sun **/
        glm::vec3 light{0.0F, 1.0F, 0.0F};
        /** engine::Engine::alpha() **/
        float alpha = 1.0F;
    };

    /**
     * Build the sign. A sign whose face cannot be opened is logged, and the village has none.
     *
     * @param context what the village is drawn on, whose colour format is the format of the pass
     *        draw() is given
     **/
    Village(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context,
        const boost::shared_ptr<v3d::asset::Manager>& assets);

    Village(const Village&) = delete;
    Village& operator=(const Village&) = delete;

    /**
     * Load each placement's model and stand an entity for it in the registry, then fit the
     * shadow map around the ones that cast. A model several placements name is loaded once. An
     * entity whose model has a skeleton is given a mixer that loops the model's first clip.
     *
     * @return why a model could not be loaded. A model drawn without part of its file is
     *         loaded, and its notes are logged as warnings
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> place(entt::registry* registry, const std::vector<Placement>& placements);

    /**
     * Build the lit scene at a size, or replace its target with one of a new size, and give the
     * camera that size's aspect.
     **/
    void resize(uint32_t width, uint32_t height);

    /**
     * Choose how the light is shown in the frame being built and in those after it. The scene is
     * built again when it changes between keeping light above white and losing it.
     *
     * @param frame the frame being built, which nothing is submitted to yet. Its passes are removed
     *        when the scene is built again, because a pass keeps every target it was told it reads.
     *        A pass asked for by name is then made again
     **/
    void show(v3d::render::realtime::frame::Frame* frame, const Display& display);

    /**
     * Draw the village into a pass, which it covers. resize() is called before the first.
     *
     * @param frame the frame being built, which the scene's own passes are added to
     * @param into the pass the graded scene goes into, before anything else is drawn there
     **/
    void draw(v3d::render::realtime::frame::Frame* frame, v3d::render::realtime::frame::Pass* into, const Moment& moment,
        const entt::registry& registry);

    /**
     * The sign's textures are made while it is drawn, so one the device refused is told after the
     * frame that asked for it.
     *
     * @return why the sign's text could not be drawn, or nothing when nothing was refused since
     *         the last call
     **/
    std::optional<v3d::type::Failure> refused();

    /**
     * @return the camera the last frame was drawn through
     **/
    const v3d::type::camera::Camera& camera() const noexcept;

    /**
     * @return the format of the scene's target, or undefined before resize()
     **/
    VkFormat format() const noexcept;

 private:
    /** What the lit pass clears to, a pale blue sky, in linear light. **/
    static constexpr glm::vec4 SKY{0.45F, 0.62F, 0.85F, 1.0F};

    /** The width of the shadow map, in texels. **/
    static constexpr uint32_t SHADOW_TEXELS = 2048;

    /**
     * How far past the casters' models the shadow map reaches, in world units. It covers the
     * length of a tree's shadow, and how far the cat's poses reach past its bind pose.
     **/
    static constexpr float SHADOW_MARGIN = 3.0F;

    /**
     * The camera's near and far planes. The orbit's eye is 30 units from the target, so the far
     * plane takes in the whole ground from any azimuth.
     **/
    static constexpr glm::vec2 CLIPPING{0.1F, 100.0F};

    /** What the sign over the well says. **/
    static constexpr const char* SIGN = "Village Well";

    /** The face the sign is set in, in the shared data directory. **/
    static constexpr const char* SIGN_FONT = "fonts/Inter-SemiBold.ttf";

    /** The sign's size, in its own pixels, and how long one of them is in the world. **/
    static constexpr float SIGN_SIZE = 64.0F;
    static constexpr float SIGN_SCALE = 1.0F / 80.0F;

    /** How far above the well's base the top of the sign stands, in world units. **/
    static constexpr float SIGN_HEIGHT = 3.2F;

    /** The sign's colour, in linear light. **/
    static constexpr glm::vec4 SIGN_COLOUR{1.0F, 0.95F, 0.8F, 1.0F};

    /** The sign's outline, in its own pixels and in linear light. **/
    static constexpr float SIGN_OUTLINE_WIDTH = 3.0F;
    static constexpr glm::vec4 SIGN_OUTLINE_COLOUR{0.08F, 0.05F, 0.03F, 1.0F};

    /** The sign's soft shadow, cast down and to the right. **/
    static constexpr glm::vec2 SIGN_SHADOW_OFFSET{4.0F, 5.0F};
    static constexpr float SIGN_SHADOW_SOFTNESS = 6.0F;
    static constexpr glm::vec4 SIGN_SHADOW_COLOUR{0.0F, 0.0F, 0.0F, 0.6F};

    /**
     * Lay the sign's words out, and make the pages their curves and effects are drawn from.
     **/
    void letter(const v3d::asset::Manager& assets);

    /**
     * Build the lit scene and the sign's quads for the kind of target the display names.
     **/
    void build(uint32_t width, uint32_t height);

    /**
     * Stand the sign over the well in the lit pass, turned to face the camera.
     **/
    void drawSign(v3d::render::realtime::frame::Pass* lit);

    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::shared_ptr<v3d::render::realtime::DeviceContext> context_;
    v3d::render::realtime::resource::MeshRegistry meshes_;
    boost::shared_ptr<v3d::render::realtime::lighting::LitScene> scene_;
    v3d::render::realtime::lighting::Settings settings_;
    std::optional<v3d::render::realtime::lighting::ShadowBounds> bounds_;
    v3d::type::camera::Camera camera_;
    Display display_;
    // the sign over the well: its words laid out once, drawn from their curves, and the world
    // quads they become, built for the lit scene's target
    boost::shared_ptr<v3d::font::text::shaping::Cache> shaping_;
    std::optional<v3d::font::text::Paragraph> sign_;
    boost::shared_ptr<v3d::ui::paint::CurveText> signText_;
    boost::shared_ptr<v3d::render::realtime::renderer::World> signs_;
};

};  // namespace diorama
