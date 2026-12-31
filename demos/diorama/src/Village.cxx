/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Village.h"

#include <api/asset/Manager.h>
#include <api/ecs/component/Mixer.h>
#include <api/ecs/component/Transform.h>
#include <api/font/face/Face.h>
#include <api/font/face/Family.h>
#include <api/font/face/FallbackChain.h>
#include <api/font/face/Library.h>
#include <api/font/text/Paragraph.h>
#include <api/font/text/shaping/Cache.h>
#include <api/font/text/style/Style.h>
#include <api/font/text/style/Effect.h>
#include <api/log/Logger.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/entity/Poses.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/renderer/World.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/ui/paint/CurvePages.h>
#include <api/ui/paint/CurveText.h>
#include <api/ui/paint/GlyphPages.h>
#include <demos/diorama/src/Layout.h>
#include <demos/diorama/src/Playing.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace diorama {

/**
 **/
Village::Village(const boost::shared_ptr<v3d::log::Logger>& logger, const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context,
    const boost::shared_ptr<v3d::asset::Manager>& assets) :
    logger_(logger),
    context_(context),
    meshes_(logger, context, assets) {
    camera_.profile().clipping(CLIPPING);
    letter(*assets);
}

/**
 **/
void Village::letter(const v3d::asset::Manager& assets) {
    // the sign's face, opened through a library of its own and held by the paragraph's style
    const std::expected<boost::shared_ptr<v3d::font::face::Face>, v3d::type::Failure> face =
        v3d::font::face::Face::open(boost::make_shared<v3d::font::face::Library>(), assets.path(SIGN_FONT));
    if (!face) {
        logger_->get()->warn("Could not create the well's sign: {}", face.error().describe());
        return;
    }
    const boost::shared_ptr<v3d::font::face::Family> family = boost::make_shared<v3d::font::face::Family>("sign");
    family->add(*face);
    v3d::font::text::style::Style style;
    style.fonts = boost::make_shared<v3d::font::face::FallbackChain>();
    style.fonts->add(family);
    style.size = SIGN_SIZE;
    style.colour = SIGN_COLOUR;
    // a shadow beneath an outline, so the sign reads against the grass and the sky alike
    style.effects = {
        v3d::font::text::style::Effect{.colour = SIGN_SHADOW_COLOUR, .width = SIGN_OUTLINE_WIDTH, .softness = SIGN_SHADOW_SOFTNESS, .offset = SIGN_SHADOW_OFFSET},
        v3d::font::text::style::Effect{.colour = SIGN_OUTLINE_COLOUR, .width = SIGN_OUTLINE_WIDTH}};
    shaping_ = boost::make_shared<v3d::font::text::shaping::Cache>("", logger_);
    sign_.emplace(shaping_, SIGN, style);

    // the sign's curves, and the fields its effects are drawn from, are textures on the device
    const boost::shared_ptr<v3d::render::realtime::resource::Textures> textures = context_->textures();
    signText_ = boost::make_shared<v3d::ui::paint::CurveText>(v3d::ui::paint::CurvePages(
        [textures](const float* texels, uint32_t width, uint32_t height) {
            return textures->texture({.data = texels, .width = width, .height = height});
        },
        [textures](const v3d::render::realtime::resource::TextureHandle& page, const glm::uvec2& at, const float* texels, const glm::uvec2& size) {
            textures->update(page, at, {.data = texels, .width = size.x, .height = size.y});
        },
        [textures](const v3d::render::realtime::resource::TextureHandle& page) { textures->release(page); }),
        v3d::ui::paint::GlyphPages(
        [textures](const unsigned char* pixels, uint32_t side, uint32_t channels) {
            return textures->texture(pixels, side, side, channels);
        },
        [textures](const v3d::render::realtime::resource::TextureHandle& page, const glm::uvec2& at, const unsigned char* pixels, const glm::uvec2& size,
            uint32_t channels) {
            textures->update(page, at, {.data = pixels, .width = size.x, .height = size.y, .channels = channels});
        },
        [textures](const v3d::render::realtime::resource::TextureHandle& page) { textures->release(page); }));
}

/**
 **/
std::expected<void, v3d::type::Failure> Village::place(entt::registry* registry, const std::vector<Placement>& placements) {
    std::map<std::string, v3d::render::realtime::resource::MeshHandle> loaded;
    for (const Placement& placement : placements) {
        if (!loaded.contains(placement.model)) {
            std::expected<v3d::render::realtime::resource::MeshRegistry::Loaded, v3d::type::Failure> model = meshes_.load(placement.model);
            if (!model) {
                return std::unexpected(std::move(model.error()));
            }
            // a model drawn without part of its file is a wrong picture, and the scene goes on
            for (const std::string& note : model->notes) {
                logger_->get()->warn("The model {}: {}", placement.model, note);
            }
            loaded[placement.model] = model->handle;
        }
        const entt::entity entity = registry->create();
        v3d::ecs::component::Transform transform;
        transform.position = placement.position;
        transform.rotation = v3d::ecs::component::aboutY(placement.yaw);
        transform.scale = glm::vec3(placement.scale);
        registry->emplace<v3d::ecs::component::Transform>(entity, transform);
        // the outline grows with the model, so one over the scale keeps it as wide as the others
        registry->emplace<v3d::render::realtime::component::Mesh>(entity,
            v3d::render::realtime::component::Mesh{loaded[placement.model], placement.castsShadow, 1.0F / placement.scale});
        const v3d::render::realtime::resource::MeshRegistry::Entry* const entry = meshes_.resolve(loaded[placement.model]);
        if (entry != nullptr && entry->skin) {
            registry->emplace<v3d::ecs::component::Mixer>(entity, playing(entry->skin));
        }
    }
    bounds_ = v3d::render::realtime::lighting::fitShadow(*registry, {}, {.margin = SHADOW_MARGIN, .meshes = &meshes_});
    return {};
}

/**
 **/
void Village::build(uint32_t width, uint32_t height) {
    scene_ = boost::make_shared<v3d::render::realtime::lighting::LitScene>(*context_, v3d::render::realtime::lighting::LitScene::Spec{
        .width = width, .height = height, .colour = display_.floating ? VK_FORMAT_R16G16B16A16_SFLOAT : VK_FORMAT_R8G8B8A8_SRGB,
        .output = context_->colourFormat(), .shadowTexels = SHADOW_TEXELS, .clearColour = SKY});
    // the sign is drawn into the lit pass, so its quads are built for that pass's target
    signs_ = boost::make_shared<v3d::render::realtime::renderer::World>(context_->services(), v3d::render::realtime::renderer::World::Spec{
        .colour = scene_->target().format(), .depth = scene_->target().depthFormat()});
}

/**
 **/
void Village::resize(uint32_t width, uint32_t height) {
    if (!scene_) {
        build(width, height);
    } else {
        scene_->resize(width, height);
    }
    camera_.profile().pixelAspect(static_cast<float>(width) / static_cast<float>(height));
}

/**
 **/
void Village::show(v3d::render::realtime::frame::Frame* frame, const Display& display) {
    const bool changed = display.floating != display_.floating;
    display_ = display;
    if (!changed || !scene_) {
        return;
    }
    const VkExtent2D extent = scene_->target().extent();
    build(extent.width, extent.height);
    while (!frame->passes().empty()) {
        // a copy, since the pass that holds the name is destroyed
        const std::string name = frame->passes().front()->name();
        frame->remove(name);
    }
}

/**
 **/
void Village::draw(v3d::render::realtime::frame::Frame* frame, v3d::render::realtime::frame::Pass* into, const Moment& moment,
    const entt::registry& registry) {
    moment.orbit.apply(&camera_);
    camera_.createProjection();
    camera_.createView();

    settings_.light = moment.light;
    v3d::render::realtime::lighting::LitScene::Shot shot{.view = camera_.view(), .projection = camera_.projection(),
        .settings = settings_, .alpha = moment.alpha, .poses = v3d::render::realtime::entity::poses(registry, moment.alpha, meshes_),
        .exposure = display_.exposure};
    if (bounds_) {
        shot.shadows = v3d::render::realtime::lighting::shadowLight(moment.light, *bounds_);
    }
    drawSign(scene_->draw(frame, into, registry, meshes_, shot));
}

/**
 **/
void Village::drawSign(v3d::render::realtime::frame::Pass* lit) {
    if (!sign_ || !signText_ || !signs_ || lit == nullptr) {
        return;
    }
    // the sign's pixels run along the camera's right and down the world's up, so it faces the
    // camera however the view is turned, and its middle stands over the well
    const glm::vec3 right = glm::normalize(glm::vec3(glm::inverse(camera_.view())[0]));
    const glm::vec3 up(0.0F, 1.0F, 0.0F);
    const float across = sign_->size().x * SIGN_SCALE;
    glm::mat4 standing(1.0F);
    standing[0] = glm::vec4(right * SIGN_SCALE, 0.0F);
    standing[1] = glm::vec4(-up * SIGN_SCALE, 0.0F);
    standing[2] = glm::vec4(glm::cross(right, up), 0.0F);
    standing[3] = glm::vec4(WELL + (up * SIGN_HEIGHT) - (right * (across / 2.0F)), 1.0F);

    v3d::render::realtime::canvas::World world;
    signText_->beginFrame();
    signText_->draw(&world, *sign_, standing);
    signs_->submit(world, lit);
}

/**
 **/
std::optional<v3d::type::Failure> Village::refused() {
    std::optional<v3d::type::Failure> refused = signText_ ? signText_->refused() : std::nullopt;
    if (refused) {
        refused->reason += ", so the sign's text could not be drawn";
    }
    return refused;
}

/**
 **/
const v3d::type::camera::Camera& Village::camera() const noexcept {
    return camera_;
}

/**
 **/
VkFormat Village::format() const noexcept {
    return scene_ ? scene_->target().format() : VK_FORMAT_UNDEFINED;
}

};  // namespace diorama
