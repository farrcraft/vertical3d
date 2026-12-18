/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/ecs/component/Transform.h>
#include <api/image/Image.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/lighting/ShadowBounds.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Shapes.h>

#include <cstddef>
#include <cstdint>
#include <optional>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>

/**
 * What the lit scene's cases share: the format and size they draw at, a cube standing on a
 * ground under a camera, and the comparison of a picture drawn with a shadow and without it.
 **/
namespace v3d::test::lit {

// the lit pipelines compute in linear light, and an SRGB target encodes it on store
inline constexpr VkFormat colourFormat = VK_FORMAT_R8G8B8A8_SRGB;
inline constexpr uint32_t width = 128;
inline constexpr uint32_t height = 128;

/**
 * How the shadow changed a picture: the pixels that are white ground without it and grey with
 * it, and the pixels that changed in any other way. A white surface in shadow drops from the lit
 * band to the mid one, and its edge blends the two, so it stays grey and gets no lighter.
 **/
struct Shading final {
    std::size_t darkened = 0;
    std::size_t otherwise = 0;
};

/** The same scene drawn without a change and with it. **/
struct Drawn {
    boost::shared_ptr<v3d::image::Image> without;
    boost::shared_ptr<v3d::image::Image> with;
};

/**
 * Add an entity carrying a transform and a mesh. Declared here because Stage places its cube and
 * ground with it.
 **/
inline entt::entity place(entt::registry* registry, const v3d::render::realtime::resource::MeshHandle& mesh,
    const glm::vec3& position, const glm::vec3& scale, bool castsShadow);

/**
 * A cube that casts on a ground that does not, and a camera looking down on them, for the lit
 * scene cases. The output is a target of the headless context's format, which is the format a
 * window's colour pass draws into.
 **/
struct Stage final {
    explicit Stage(v3d::test::Headless* headless) :
        assets(boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger)),
        meshes(headless->logger, headless->context, assets),
        output(boost::make_shared<v3d::render::realtime::frame::RenderTarget>(*headless->context,
            v3d::render::realtime::frame::RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat})) {
        v3d::asset::media::registerLoaders(*assets, headless->logger);
        place(&registry, meshes.add("crate", cube(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F))), glm::vec3(0.0F, 0.5F, 0.0F),
            glm::vec3(1.0F), true);
        place(&registry, meshes.add("ground", cube(glm::vec4(1.0F))), glm::vec3(0.0F, -0.05F, 0.0F),
            glm::vec3(6.0F, 0.1F, 6.0F), false);
        v3d::type::camera::Isometric orbit;
        orbit.target(glm::vec3(0.0F));
        orbit.zoom(3.0F);
        camera.profile().clipping(glm::vec2(0.1F, 100.0F));
        orbit.apply(&camera);
        camera.createProjection();
        camera.createView();
    }

    /** A shot through the camera, with the given shadows. **/
    v3d::render::realtime::lighting::LitScene::Shot shot(const v3d::render::realtime::lighting::LitScene::Shadows& shadows) const {
        return v3d::render::realtime::lighting::LitScene::Shot{.view = camera.view(), .projection = camera.projection(), .shadows = shadows};
    }

    /** The light matrix of one map fitted to the casters. **/
    glm::mat4 light() const {
        namespace lighting = v3d::render::realtime::lighting;
        const std::optional<lighting::ShadowBounds> bounds = lighting::fitShadow(registry, {}, {.margin = 2.0F});
        BOOST_REQUIRE(bounds);
        return lighting::shadowLight(lighting::Settings().light, *bounds);
    }

    boost::shared_ptr<v3d::asset::Manager> assets;
    v3d::render::realtime::resource::MeshRegistry meshes;
    entt::registry registry;
    v3d::type::camera::Camera camera;
    boost::shared_ptr<v3d::render::realtime::frame::RenderTarget> output;
};

inline entt::entity place(entt::registry* registry, const v3d::render::realtime::resource::MeshHandle& mesh,
    const glm::vec3& position, const glm::vec3& scale, bool castsShadow) {
    const entt::entity entity = registry->create();
    v3d::ecs::component::Transform transform;
    transform.position = position;
    transform.scale = scale;
    registry->emplace<v3d::ecs::component::Transform>(entity, transform);
    registry->emplace<v3d::render::realtime::component::Mesh>(entity, v3d::render::realtime::component::Mesh{mesh, castsShadow});
    return entity;
}

/**
 * Compare a picture drawn with a shadow to the same picture drawn without it.
 **/
inline Shading compare(const Drawn& drawn) {
    const boost::shared_ptr<v3d::image::Image>& without = drawn.without;
    const boost::shared_ptr<v3d::image::Image>& with = drawn.with;
    Shading shading;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(with->width()) * with->height(); texel++) {
        const unsigned char* before = without->data() + (texel * 4);
        const unsigned char* after = with->data() + (texel * 4);
        if (before[0] == after[0] && before[1] == after[1] && before[2] == after[2]) {
            continue;
        }
        const bool white = before[0] == 255 && before[1] == 255 && before[2] == 255;
        const bool grey = after[0] == after[1] && after[1] == after[2] && after[0] < 255;
        if (white && grey) {
            shading.darkened++;
        } else {
            shading.otherwise++;
        }
    }
    return shading;
}

};  // namespace v3d::test::lit
