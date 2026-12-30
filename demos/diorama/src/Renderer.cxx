/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Renderer.h"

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
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/renderer/World.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/ui/paint/CurvePages.h>
#include <api/ui/paint/CurveText.h>
#include <api/ui/paint/GlyphPages.h>
#include <api/ui/shell/Screen.h>
#include <api/window/Window.h>
#include <demos/diorama/src/Layout.h>
#include <demos/diorama/src/Playing.h>

#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <stdexcept>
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
Renderer::Renderer(const boost::shared_ptr<v3d::log::Logger>& logger, v3d::shell::Shell* shell) :
    logger_(logger),
    shell_(shell),
    engine_(logger) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::start(const boost::shared_ptr<v3d::window::Window>& window,
    const boost::shared_ptr<v3d::asset::Manager>& assets) {
    if (std::expected<void, v3d::type::Failure> initialized = engine_.initialize(window); !initialized) {
        return initialized;
    }
    meshes_ = boost::make_shared<v3d::render::realtime::resource::MeshRegistry>(logger_, engine_.context(), assets);
    camera_.profile().clipping(CLIPPING);

    // after the engine is initialized, because the screen's atlas is uploaded through it
    shell_->present(&engine_, v3d::shell::Shell::game());
    screen_ = shell_->screen();

    // the sign's face, opened through a library of its own and held by the paragraph's style
    const std::expected<boost::shared_ptr<v3d::font::face::Face>, v3d::type::Failure> face =
        v3d::font::face::Face::open(boost::make_shared<v3d::font::face::Library>(), assets->path(SIGN_FONT));
    if (!face) {
        logger_->get()->warn("Could not create the well's sign: {}", face.error().describe());
        return {};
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
    const boost::shared_ptr<v3d::render::realtime::resource::Textures> textures = engine_.textures();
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
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::place(entt::registry* registry, const std::vector<Placement>& placements) {
    std::map<std::string, v3d::render::realtime::resource::MeshHandle> loaded;
    for (const Placement& placement : placements) {
        if (!loaded.contains(placement.model)) {
            std::expected<v3d::render::realtime::resource::MeshRegistry::Loaded, v3d::type::Failure> model = meshes_->load(placement.model);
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
        const v3d::render::realtime::resource::MeshRegistry::Entry* const entry = meshes_->resolve(loaded[placement.model]);
        if (entry != nullptr && entry->skin) {
            registry->emplace<v3d::ecs::component::Mixer>(entity, playing(entry->skin));
        }
    }
    bounds_ = v3d::render::realtime::lighting::fitShadow(*registry, {}, {.margin = SHADOW_MARGIN, .meshes = meshes_.get()});
    return {};
}

/**
 **/
void Renderer::resize(uint32_t width, uint32_t height) {
    if (!scene_) {
        const boost::shared_ptr<v3d::render::realtime::DeviceContext> context = engine_.context();
        scene_ = boost::make_shared<v3d::render::realtime::lighting::LitScene>(*context, v3d::render::realtime::lighting::LitScene::Spec{
            .width = width, .height = height, .output = context->colourFormat(), .shadowTexels = SHADOW_TEXELS,
            .clearColour = SKY});
        // the sign is drawn into the lit pass, so its quads are built for that pass's target
        signs_ = boost::make_shared<v3d::render::realtime::renderer::World>(context->services(), v3d::render::realtime::renderer::World::Spec{
            .colour = scene_->target().format(), .depth = scene_->target().depthFormat()});
    } else {
        scene_->resize(width, height);
    }
    camera_.profile().pixelAspect(static_cast<float>(width) / static_cast<float>(height));
}

/**
 **/
std::expected<void, v3d::type::Failure> Renderer::draw(const v3d::type::camera::Isometric& orbit, const glm::vec3& light, float alpha,
    const entt::registry& registry) {
    // the sign's textures are made while it is drawn, so one the device refused is told here, a
    // frame later
    if (std::optional<v3d::type::Failure> refused = signText_ ? signText_->refused() : std::nullopt) {
        refused->reason += ", so the sign's text could not be drawn";
        return std::unexpected(std::move(*refused));
    }
    if (const std::expected<bool, v3d::type::Failure> begun = shell_->begin(); !begun || !*begun) {
        return begun.transform([](bool) {});
    }
    if (screen_->resized()) {
        resize(screen_->canvas().width(), screen_->canvas().height());
    }

    orbit.apply(&camera_);
    camera_.createProjection();
    camera_.createView();

    settings_.light = light;
    v3d::render::realtime::lighting::LitScene::Shot shot{.view = camera_.view(), .projection = camera_.projection(),
        .settings = settings_, .alpha = alpha, .poses = v3d::render::realtime::entity::poses(registry, alpha, *meshes_)};
    if (bounds_) {
        shot.shadows = v3d::render::realtime::lighting::shadowLight(light, *bounds_);
    }

    // the grade covers the whole of the colour pass, so the scene goes into it first, and the
    // menu and the statistics are drawn over it in submission order
    const boost::shared_ptr<v3d::render::realtime::frame::Frame> frame = engine_.frame();
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> colour = frame->pass(v3d::render::realtime::WindowRenderer::colourPass);
    v3d::render::realtime::frame::Pass* lit = scene_->draw(frame.get(), colour.get(), registry, *meshes_, shot);
    drawSign(lit);

    return shell_->end(colour.get(), 0, shell_->sample());
}

/**
 **/
void Renderer::drawSign(v3d::render::realtime::frame::Pass* lit) {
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
const v3d::type::camera::Camera& Renderer::camera() const noexcept {
    return camera_;
}

/**
 **/
void Renderer::shutdown() {
    // the shell has waited for the device to finish every frame, so the scene's targets are
    // released at once. The models' buffers are retired, and go with the engine's context
    scene_.reset();
    signs_.reset();
    signText_.reset();
    meshes_.reset();
    engine_.shutdown();
}

};  // namespace diorama
