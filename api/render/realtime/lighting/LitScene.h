/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/render/realtime/renderer/Grade.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/entity/Poses.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/lighting/Cascades.h>
#include <api/render/realtime/renderer/Lit.h>
#include <api/render/realtime/renderer/Meter.h>
#include <api/render/realtime/renderer/Services.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime {
class DeviceContext;
};  // namespace v3d::render::realtime

namespace v3d::render::realtime::frame {
class Frame;
};  // namespace v3d::render::realtime::frame

/**
 * Lit scenes: the light, the cel bands, the outline and the shadow map.
 **/
namespace v3d::render::realtime::lighting {

/**
 * A lit scene: its shadow map, the target it is drawn into, the lit renderer and the grade
 * that carries it into the app's own pass.
 *
 * draw() adds a frame's passes in an order the frame records correctly however it was built.
 * Each shadow pass draws one cascade into its layer of the map. The lit pass reads the map,
 * draws the registry's meshes into the scene target, and names the scene both kinds of pass
 * share. The grade is submitted to the pass the caller hands in, which reads the scene target.
 * A scene in a floating-point target keeps light brighter than the screen shows, and the grade
 * shows it at the shot's exposure, or at one that follows the scene's brightness.
 * Every rule the three passes have to keep between them is kept here. The scene is written
 * before any draw names it. Each shadow pass names its depth bias, its layer and its cascade.
 * Each reader names what it reads.
 *
 * The passes are named after the scene, so two scenes drawn into one frame have passes of
 * their own. Each grades into a pass of its own, since a grade covers the whole of its pass.
 **/
class LitScene final {
 public:
    /**
     * What the scene's targets and pipelines are built as.
     **/
    struct Spec final {
        std::string name = "lit";  /**< the lit pass's name, which the shadow passes' names start with **/
        uint32_t width = 0;        /**< the scene target's size in pixels **/
        uint32_t height = 0;
        /**
         * The scene target's colour. An _SRGB format loses light above white. R16G16B16A16_SFLOAT
         * keeps it, and the scene is shown through the tone map at Shot::exposure. No other format
         * is taken.
         **/
        VkFormat colour = VK_FORMAT_R8G8B8A8_SRGB;
        /** the format of what the grade draws into, such as DeviceContext::colourFormat() **/
        VkFormat output = VK_FORMAT_UNDEFINED;
        /** the depth format of the pass the grade is drawn in, or undefined for none **/
        VkFormat outputDepth = VK_FORMAT_UNDEFINED;
        /** each layer of the shadow map's width in texels, or zero for a scene with no shadow **/
        uint32_t shadowTexels = 2048;
        /** how many cascades the map holds a layer for, 1 to lighting::maximumCascades **/
        uint32_t cascades = 1;
        glm::vec4 clearColour{0.0F, 0.0F, 0.0F, 1.0F};  /**< what the lit pass clears to, in linear light **/
        boost::shared_ptr<image::Image> grade;            /**< the grade's table, or empty for the identity **/
        renderer::Lit::Shaders shaders = renderer::Lit::Shaders::embedded();
        /** the winding of a face towards the camera, as renderer::Lit::Spec names it **/
        VkFrontFace front = VK_FRONT_FACE_CLOCKWISE;
    };

    /**
     * What a frame's shadows are drawn through. Nothing draws no shadow. One matrix, from
     * lighting::shadowLight(), is one map that every caster is drawn into. Cascades, from
     * lighting::fitCascades(), draw a pass for each, and leave out a static caster that cannot
     * reach a cascade.
     **/
    using Shadows = std::variant<std::monostate, glm::mat4, lighting::Cascades>;

    /**
     * What one frame of the scene is drawn from.
     **/
    struct Shot final {
        glm::mat4 view{1.0F};
        glm::mat4 projection{1.0F};
        lighting::Settings settings;
        Shadows shadows;
        float alpha = 1.0F;  /**< engine::Engine::alpha(), how far the frame is between two steps **/
        /** this frame's poses of the skinned entities, or empty for static models only **/
        entity::Poses poses;
        /**
         * How much the scene's light is scaled by before the tone map, in stops: 1 doubles it and
         * -1 halves it. A scene in an _SRGB target ignores it.
         **/
        float exposure = 0.0F;
        /**
         * How the exposure follows the scene's brightness, or nothing for a fixed one. The
         * exposure above is then added to the one the scene asks for. A scene in an _SRGB target
         * ignores it. The first shot that names it makes the passes that measure the scene.
         **/
        std::optional<renderer::Meter::Follow> follow{};
    };

    /**
     * @param context the device and the stores the scene is built on. The scene holds what it
     *        uses of them, and not the context
     * @param spec the targets' sizes and formats, the shadow map's layers, and the shaders
     * @throw std::runtime_error if a target or a pipeline cannot be built, or if the size is zero.
     *        It is also thrown for a spec that names no output format, a colour format the scene
     *        does not take, or cascades outside 1 to maximumCascades
     **/
    LitScene(const DeviceContext& context, const Spec& spec);

    /**
     * Release the grade's source and the shadow map's registration through the ring, so a frame
     * in flight finishes with them.
     **/
    ~LitScene();

    LitScene(const LitScene&) = delete;
    LitScene& operator=(const LitScene&) = delete;

    /**
     * Replace the scene target with one of a new size, as a window that changed size needs.
     * The grade reads the new target from the next frame drawn.
     *
     * @throw std::runtime_error if either dimension is zero, and the scene keeps its old target,
     *        or if the grade or the meter cannot bind the new one, and it goes on reading the
     *        old one
     **/
    void resize(uint32_t width, uint32_t height);

    /**
     * Add this frame's passes, and draw the registry's meshes into them.
     *
     * Call it once a frame, while the frame is built, and before anything else is submitted to
     * the pass the grade goes into, since the grade covers the whole of it. A second call before
     * the frame is submitted would add its draws to the first call's passes, and rewrite the
     * scene those draws name, so it throws.
     *
     * @param frame the frame being built, which the shadow and lit passes are added to. A shadow
     *        pass of a cascade the shot does not draw is removed from it
     * @param into the pass the graded scene is drawn into, such as the window's colour pass. It
     *        is the caller's, and draws into something of the output format
     * @param registry the entities whose meshes are drawn
     * @param meshes resolves each entity's component::Mesh to its parts
     * @param shot the camera, lighting, shadows, alpha and poses this frame is drawn with
     * @return the lit pass, for anything else the scene draws after its meshes, such as world
     *         quads built against target()'s formats
     * @throw std::runtime_error if the shot names more cascades than the map has layers, names
     *        shadows for a scene built with none, or the scene was drawn into this frame already.
     *        It is also thrown if the passes that follow the scene cannot be made
     * @throw std::invalid_argument if the shot follows the scene by numbers Meter::submit() refuses
     **/
    frame::Pass* draw(frame::Frame* frame, frame::Pass* into, const entt::registry& registry, const resource::MeshRegistry& meshes, const Shot& shot);

    /**
     * @return the target the lit pass draws into
     **/
    const frame::RenderTarget& target() const noexcept;

    /**
     * @return the lit renderer, for an app that adds draws of its own to the lit pass
     **/
    renderer::Lit& lit() noexcept;

    /**
     * @return the grade, for an app that changes its table
     **/
    renderer::Grade& grade() noexcept;

 private:
    /**
     * Make the meter and the sources that show the scene at its exposure, unless they are made.
     **/
    void follow();

    /**
     * Bind the scene to the grade at each slot of a meter's exposure.
     **/
    std::vector<resource::MaterialHandle> followed(const renderer::Meter& meter);

    /**
     * The scene target, after the checks every other member is built on.
     **/
    static boost::shared_ptr<frame::RenderTarget> sceneTarget(const DeviceContext& context, const LitScene::Spec& spec);

    /**
     * The shadow map: a sampled depth layer per cascade, or nothing for a scene with no shadow.
     **/
    static boost::shared_ptr<frame::RenderTarget> shadowMap(const DeviceContext& context, const LitScene::Spec& spec);

    /**
     * The lit pipelines, built against the scene target and the shadow map, if there is one.
     **/
    static renderer::Lit::Spec litSpec(const LitScene::Spec& spec, const frame::RenderTarget& scene, const boost::shared_ptr<frame::RenderTarget>& map);

    std::string name_;
    glm::vec4 clearColour_;
    renderer::Services services_;
    /** the ring's frame turn when the scene was last drawn, which a second draw is refused at **/
    std::optional<uint64_t> drawn_;
    boost::shared_ptr<frame::RenderTarget> scene_;
    boost::shared_ptr<frame::RenderTarget> map_;  /**< null for a scene with no shadow **/
    resource::TextureHandle mapTexture_;
    renderer::Lit lit_;
    renderer::Grade grade_;
    resource::MaterialHandle source_;
    boost::shared_ptr<renderer::Meter> meter_;         /**< null until a shot follows the scene **/
    std::vector<resource::MaterialHandle> followed_;  /**< the scene at each slot of the meter's exposure **/
};

};  // namespace v3d::render::realtime::lighting
