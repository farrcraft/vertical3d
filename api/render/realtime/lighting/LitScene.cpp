/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LitScene.h"

#include "Cascades.h"

#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/renderer/Grade.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/entity/Meshes.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/renderer/Lit.h>
#include <api/render/realtime/vulkan/pipeline/Formats.h>

#include <cstdint>
#include <exception>
#include <stdexcept>
#include <string>
#include <variant>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::lighting {

/**
 **/
boost::shared_ptr<frame::RenderTarget> LitScene::sceneTarget(const DeviceContext& context, const LitScene::Spec& spec) {
    if (spec.output == VK_FORMAT_UNDEFINED) {
        throw std::runtime_error("The lit scene " + spec.name + " names no format for its grade to draw into");
    }
    // any other format would clamp or encode the light in a way the grade does not undo
    if (!vulkan::pipeline::encodesSrgb(spec.colour) && spec.colour != VK_FORMAT_R16G16B16A16_SFLOAT) {
        throw std::runtime_error("The lit scene " + spec.name + " asks for a target in format " + std::to_string(spec.colour) +
            ", and it can be drawn only into an _SRGB format or R16G16B16A16_SFLOAT");
    }
    if (spec.cascades == 0 || spec.cascades > lighting::maximumCascades) {
        throw std::runtime_error("The lit scene " + spec.name + " asks for " + std::to_string(spec.cascades) +
            " cascades, and a shadow map holds 1 to " + std::to_string(lighting::maximumCascades));
    }
    return boost::make_shared<frame::RenderTarget>(context,
        frame::RenderTarget::Spec{.width = spec.width, .height = spec.height, .colour = spec.colour, .depth = true});
}

/**
 **/
boost::shared_ptr<frame::RenderTarget> LitScene::shadowMap(const DeviceContext& context, const LitScene::Spec& spec) {
    if (spec.shadowTexels == 0) {
        return boost::shared_ptr<frame::RenderTarget>();
    }
    return boost::make_shared<frame::RenderTarget>(context, frame::RenderTarget::Spec{.width = spec.shadowTexels, .height = spec.shadowTexels,
        .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true, .layers = spec.cascades});
}

/**
 **/
renderer::Lit::Spec LitScene::litSpec(const LitScene::Spec& spec, const frame::RenderTarget& scene, const boost::shared_ptr<frame::RenderTarget>& map) {
    return renderer::Lit::Spec{.colour = scene.format(), .depth = scene.depthFormat(),
        .shadow = map ? map->depthFormat() : VK_FORMAT_UNDEFINED, .shaders = spec.shaders, .front = spec.front};
}

/**
 **/
LitScene::LitScene(const DeviceContext& context, const Spec& spec) :
    name_(spec.name),
    clearColour_(spec.clearColour),
    logger_(context.logger()),
    textures_(context.textures()),
    ring_(context.ring()),
    scene_(sceneTarget(context, spec)),
    map_(shadowMap(context, spec)),
    lit_(context.services(), litSpec(spec, *scene_, map_)),
    grade_(context.services(), renderer::Grade::Spec{.colour = spec.output, .depth = spec.outputDepth, .strip = spec.grade}) {
    if (map_) {
        mapTexture_ = textures_->depthTexture(*map_);
    }
    try {
        source_ = grade_.source(*scene_);
    } catch (...) {
        // no destructor runs for a constructor that throws
        if (mapTexture_.valid()) {
            textures_->release(mapTexture_);
        }
        throw;
    }
}

/**
 **/
LitScene::~LitScene() {
    // a destructor must not throw. A release only retires objects through the ring, which
    // throws only when out of memory. They then stay registered until the context is destroyed
    try {
        grade_.release(source_);
        if (mapTexture_.valid()) {
            textures_->release(mapTexture_);
        }
    } catch (const std::exception& error) {
        logger_->get()->error("The lit scene {} could not release its grade source and shadow map: {}", name_, error.what());
    }
}

/**
 **/
void LitScene::resize(uint32_t width, uint32_t height) {
    scene_->recreate(width, height);
    // the source names the old images, which recreate() retired, so the new ones are bound
    // before the old source goes, and a bind that throws leaves the old source in use
    const resource::MaterialHandle replaced = source_;
    source_ = grade_.source(*scene_);
    grade_.release(replaced);
}

/**
 **/
frame::Pass* LitScene::draw(frame::Frame* frame, frame::Pass* into, const entt::registry& registry, const resource::MeshRegistry& meshes, const Shot& shot) {
    const lighting::Cascades* cascades = std::get_if<lighting::Cascades>(&shot.shadows);
    const glm::mat4* light = std::get_if<glm::mat4>(&shot.shadows);
    const bool shadowed = cascades != nullptr || light != nullptr;
    if (shadowed && !map_) {
        throw std::runtime_error("The lit scene " + name_ + " was built with no shadow map, and a frame named shadows for it");
    }
    if (cascades != nullptr && (cascades->count == 0 || cascades->count > map_->layers())) {
        throw std::runtime_error("The lit scene " + name_ + " has a shadow map of " + std::to_string(map_->layers()) +
            " layers, and a frame named " + std::to_string(cascades->count) + " cascades");
    }
    if (drawn_ == ring_->turns()) {
        throw std::runtime_error("The lit scene " + name_ + " was drawn into this frame already");
    }
    drawn_ = ring_->turns();

    // the scene is written first, because every draw below adds its object to it
    const float texel = map_ ? 1.0F / static_cast<float>(map_->extent().width) : 1.0F;
    const lighting::SceneUniforms uniforms = cascades != nullptr ? lighting::pack(shot.settings, *cascades, texel)
        : lighting::pack(shot.settings, light != nullptr ? *light : glm::mat4(1.0F), texel);
    VkDescriptorSet scene = lit_.scene(uniforms, shadowed ? mapTexture_ : resource::TextureHandle(), shot.poses.palette());

    uint32_t passes = 0;
    if (cascades != nullptr) {
        passes = cascades->count;
    } else if (light != nullptr) {
        passes = 1;
    }
    for (uint32_t cascade = 0; cascade < passes; cascade++) {
        const boost::shared_ptr<frame::Pass> casting = frame->pass(name_ + " shadow " + std::to_string(cascade));
        casting->target(map_);
        casting->layer(cascade);
        casting->depth(true);
        casting->scene(scene);
        casting->depthBias(shot.settings.constantBias, shot.settings.slopeBias);
        entity::Casting casts{.cascade = cascade};
        if (cascades != nullptr) {
            casts.covers = cascades->bounds[cascade];
            casts.towards = shot.settings.light;
        }
        entity::casters(registry, shot.alpha, meshes, &lit_, casting.get(), shot.poses, casts);
    }
    // a frame keeps its passes from one frame to the next, so a cascade drawn last frame and
    // not this one would still clear its layer and be timed
    const uint32_t layers = map_ ? map_->layers() : 0U;
    for (uint32_t cascade = passes; cascade < layers; cascade++) {
        frame->remove(name_ + " shadow " + std::to_string(cascade));
    }

    const boost::shared_ptr<frame::Pass> drawn = frame->pass(name_);
    drawn->target(scene_);
    drawn->depth(true);
    if (shadowed) {
        drawn->reads(map_);
    }
    drawn->clearColour(clearColour_);
    drawn->camera(shot.view, shot.projection);
    drawn->scene(scene);
    entity::meshes(registry, shot.alpha, meshes, &lit_, shot.settings.outline, drawn.get(), shot.poses);

    into->reads(scene_);
    grade_.submit(source_, into, shot.exposure);
    return drawn.get();
}

/**
 **/
const frame::RenderTarget& LitScene::target() const noexcept {
    return *scene_;
}

/**
 **/
renderer::Lit& LitScene::lit() noexcept {
    return lit_;
}

/**
 **/
renderer::Grade& LitScene::grade() noexcept {
    return grade_;
}

};  // namespace v3d::render::realtime::lighting
