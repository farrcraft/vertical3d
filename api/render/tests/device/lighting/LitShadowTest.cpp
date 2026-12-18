/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/image/Image.h>
#include <api/render/realtime/lighting/ShadowBounds.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/lighting/Settings.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/entity/Meshes.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/lighting/Shadow.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/realtime/vulkan/frame/DepthBuffer.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/Lit.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Isometric.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Shapes.h>
#include <api/render/tests/device/lighting/Stage.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>
#include <glm/geometric.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::resource::MeshHandle;
using v3d::render::realtime::resource::MeshRegistry;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::vulkan::frame::Capture;
using v3d::render::realtime::frame::Recorder;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::Lit;
using v3d::test::cube;
using v3d::test::lit::colourFormat;
using v3d::test::lit::compare;
using v3d::test::lit::height;
using v3d::test::lit::place;
using v3d::test::lit::Shading;
using v3d::test::lit::Stage;
using v3d::test::lit::width;

namespace lighting = v3d::render::realtime::lighting;

namespace {

/**
 * A white ground and a red cube standing on it, drawn after a shadow pass, and the picture.
 *
 * @param strength lighting::Settings::shadowStrength, so a case can draw the same frame with the
 *        shadow ignored
 * @param frames how many frames to draw into the same shadow map. Every frame but the last is
 *        submitted without waiting, as a presented frame is, so two of them are in flight at once
 **/
boost::shared_ptr<v3d::image::Image> drawShadowed(v3d::test::Headless* headless, float strength, const std::string& path,
    int frames = 1) {
    const uint32_t mapSize = 256;
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat, .depth = true});
    const boost::shared_ptr<RenderTarget> map = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = mapSize, .height = mapSize, .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true});

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger);

    v3d::asset::media::registerLoaders(*assets, headless->logger);
    MeshRegistry meshes(headless->logger, headless->context, assets);
    const MeshHandle crate = meshes.add("crate", cube(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));
    const MeshHandle ground = meshes.add("ground", cube(glm::vec4(1.0F)));

    Lit lit(headless->context->services(), Lit::Spec{.colour = colourFormat, .depth = target->depthFormat(), .shadow = map->depthFormat()});

    entt::registry registry;
    place(&registry, crate, glm::vec3(0.0F, 0.5F, 0.0F), glm::vec3(1.0F), true);
    // thin, and topped at zero, so the cube stands on it. It casts nothing, so the fit is the
    // cube's alone
    place(&registry, ground, glm::vec3(0.0F, -0.05F, 0.0F), glm::vec3(6.0F, 0.1F, 6.0F), false);

    v3d::type::camera::Isometric orbit;
    orbit.target(glm::vec3(0.0F));
    orbit.zoom(3.0F);
    v3d::type::camera::Camera camera;
    camera.profile().clipping(glm::vec2(0.1F, 100.0F));
    orbit.apply(&camera);
    camera.createProjection();
    camera.createView();

    lighting::Settings settings;
    settings.outline = 0.0F;
    settings.shadowStrength = strength;

    const std::optional<lighting::ShadowBounds> bounds =
        lighting::fitShadow(registry, {}, {.margin = 2.0F});
    if (!bounds) {
        BOOST_ERROR("a cube that casts gave no fit");
        return boost::shared_ptr<v3d::image::Image>();
    }
    const glm::mat4 light = lighting::shadowLight(settings.light, *bounds);

    for (int drawn = 1; ; drawn++) {
        // each frame writes its own scene, which its objects are added to
        VkDescriptorSet scene = lit.scene(lighting::pack(settings, light, 1.0F / mapSize),
            headless->context->textures()->depthTexture(*map));
        // the lit pass is made first, as an engine's colour pass is, and reads the map, so the
        // frame records the shadow pass ahead of it
        Frame frame;
        const boost::shared_ptr<Pass> pass = frame.pass("lit");
        const boost::shared_ptr<Pass> casting = frame.pass("shadow");
        casting->target(map);
        casting->depth(true);
        casting->scene(scene);
        casting->depthBias(settings.constantBias, settings.slopeBias);
        v3d::render::realtime::entity::casters(registry, 1.0F, meshes, &lit, casting.get());

        pass->reads(map);
        pass->target(target);
        pass->depth(true);
        pass->clearColour(glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
        pass->camera(camera.view(), camera.projection());
        pass->scene(scene);
        v3d::render::realtime::entity::meshes(registry, 1.0F, meshes, &lit, settings.outline, pass.get());

        if (drawn == frames) {
            return headless->picture(frame, *target, path);
        }
        VkCommandBuffer commands = headless->context->ring()->begin();
        Recorder::record(commands, frame, Recorder::Target(), *headless->context->resources(),
            headless->context->frameUniforms().get());
        headless->submit(commands);
    }
}

/**
 * A caster is drawn into a shadow map at the depth the light's matrix gives it. This is the
 * depth target's case again, with the quads standing in the world and drawn through Lit's
 * shadow pipeline and lighting::shadowLight. The depths are exact for the same reason: each front
 * face is a plane of one depth, at a quarter and three quarters of the light's range.
 *
 * A third entity that casts no shadow stands nearer the light over the right quad. If it were
 * drawn into the map, it would put its own depth there.
 *
 * The depth stored is the face nearest the light. With the shadow pipeline culling the wrong
 * way round, it would be the far face of each block instead.
 *
 * @param hand the hand the light's matrix is built in
 * @param front the front face Lit is built with
 **/
void checkCasterDepths(v3d::type::camera::Profile::Hand hand, VkFrontFace front) {
    const uint32_t size = 16;
    v3d::test::Headless headless(colourFormat, size, size);
    const boost::shared_ptr<RenderTarget> map = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = size, .height = size, .colour = VK_FORMAT_UNDEFINED, .depth = true, .sampledDepth = true});
    if (map->depthFormat() != VK_FORMAT_D32_SFLOAT) {
        BOOST_TEST_MESSAGE("The device gives no sampled D32_SFLOAT, so there is no exact depth to compare");
        return;
    }

    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless.logger);

    v3d::asset::media::registerLoaders(*assets, headless.logger);
    MeshRegistry meshes(headless.logger, headless.context, assets);
    const MeshHandle block = meshes.add("block", cube(glm::vec4(1.0F)));
    Lit lit(headless.context->services(),
        Lit::Spec{.colour = colourFormat,
            .depth = v3d::render::realtime::vulkan::frame::DepthBuffer::chooseFormat(headless.device->physical()),
            .shadow = map->depthFormat(), .front = front});

    // the light looks along +z from two units out, over a sphere of one. A face at z = -1 is
    // therefore a quarter of the way into its range, and one at z = 1 three quarters. Each
    // block is half a unit wide and spans the same rectangles as the depth target's two quads
    entt::registry registry;
    const glm::vec3 scale(0.5F, 1.0F, 1.0F);
    place(&registry, block, glm::vec3(-0.5F, 0.0F, -0.5F), scale, true);
    place(&registry, block, glm::vec3(0.5F, 0.0F, 1.5F), scale, true);
    place(&registry, block, glm::vec3(0.5F, 0.0F, 0.5F), scale, false);

    const glm::mat4 light = lighting::shadowLight(glm::vec3(0.0F, 0.0F, -1.0F), {.centre = glm::vec3(0.0F), .radius = 1.0F}, hand);

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("shadow");
    pass->target(map);
    pass->depth(true);
    pass->scene(lit.scene(lighting::pack(lighting::Settings(), light, 1.0F / size)));
    // the pipeline is biased, so the pass must name a bias. It names zero, so the depths stay
    // exact
    pass->depthBias(0.0F, 0.0F);
    v3d::render::realtime::entity::casters(registry, 1.0F, meshes, &lit, pass.get());
    // the two that cast share a mesh, so they are one draw of two instances
    BOOST_CHECK_EQUAL(pass->items().size(), 1U);

    Capture capture(headless.device, headless.context->ring(), headless.logger);
    headless.draw(frame, *map, &capture, v3d::test::Headless::Read::Depth);

    BOOST_CHECK(headless.silent());
    const std::vector<float> depths = capture.depth();
    BOOST_REQUIRE_EQUAL(depths.size(), static_cast<std::size_t>(size) * size);
    const auto at = [&depths](uint32_t x, uint32_t y) { return depths[(static_cast<std::size_t>(y) * size) + x]; };
    // the mirrored hand mirrors the map, so the two blocks change sides
    const bool mirrored = hand == v3d::type::camera::Profile::Hand::DirectionCrossUp;
    BOOST_CHECK_EQUAL(at(mirrored ? 11 : 4, 8), 0.25F);
    BOOST_CHECK_EQUAL(at(mirrored ? 4 : 11, 8), 0.75F);
    BOOST_CHECK_EQUAL(at(8, 8), 1.0F);
    BOOST_CHECK_EQUAL(at(0, 0), 1.0F);
}

BOOST_AUTO_TEST_SUITE(lit_scene_test)

/**
 * A caster is drawn into a shadow map at the depth the light's matrix gives it, under the
 * default hand: checkCasterDepths.
 **/
BOOST_AUTO_TEST_CASE(a_caster_is_drawn_into_the_shadow_map_at_its_depth) {
    checkCasterDepths(v3d::type::camera::Profile::Hand::UpCrossDirection, VK_FRONT_FACE_CLOCKWISE);
}

/**
 * The same casters through a light built in the mirrored hand, by a Lit whose front face is
 * counter clockwise. A shadow pipeline left at clockwise would store each block's far face.
 **/
BOOST_AUTO_TEST_CASE(a_caster_is_drawn_into_the_shadow_map_under_the_mirrored_hand) {
    checkCasterDepths(v3d::type::camera::Profile::Hand::DirectionCrossUp, VK_FRONT_FACE_COUNTER_CLOCKWISE);
}

/**
 * Two frames in flight share one shadow map. The second frame's shadow pass writes the map
 * while the first frame's lit pass may still be sampling it, so the barrier before the shadow
 * pass writes the map has to wait for that read. Only synchronization validation reports a
 * barrier that does not wait, so the case checks that the layer is silent.
 **/
BOOST_AUTO_TEST_CASE(a_shadow_map_is_shared_by_frames_in_flight) {
    v3d::test::Headless headless(colourFormat, width, height);

    const boost::shared_ptr<v3d::image::Image> picture = drawShadowed(&headless, 1.0F, "data_out/lit_shadow_twice.png", 2);
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());
}

/**
 * A cube on the ground, with a shadow pass before the lit pass and the map read through the
 * scene set. Where the shadow falls depends on PCF and the implementation's filtering, so there
 * is no reference picture. The case checks that the validation layer reports no errors, and
 * compares the frame against the same frame drawn with the shadow ignored: some white ground
 * went grey, and nothing else changed. Too little bias makes a surface shadow itself, which
 * would show as a change on the cube.
 *
 * The picture is written to data_out/lit_shadow.png for a person to look at.
 **/
BOOST_AUTO_TEST_CASE(a_shadow_falls_on_the_ground) {
    v3d::test::Headless headless(colourFormat, width, height);

    const boost::shared_ptr<v3d::image::Image> ignored = drawShadowed(&headless, 0.0F, "data_out/lit_unshadowed.png");
    BOOST_REQUIRE(ignored);
    const boost::shared_ptr<v3d::image::Image> picture = drawShadowed(&headless, 1.0F, "data_out/lit_shadow.png");
    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());

    const Shading shading = compare({.without = ignored, .with = picture});
    BOOST_TEST_MESSAGE("ground darkened " << shading.darkened << ", anything else changed " << shading.otherwise);
    BOOST_CHECK_GT(shading.darkened, 0U);
    BOOST_CHECK_EQUAL(shading.otherwise, 0U);
}

/**
 * With the registry given, the fit covers each caster's whole model, not its origin. A unit
 * cube's sphere has a radius of sqrt(3) / 2, and a tower four times as tall has four times that.
 * A caster whose mesh does not resolve is fitted at its position, as with no registry.
 **/
BOOST_AUTO_TEST_CASE(the_fit_covers_each_casters_model) {
    v3d::test::Headless headless(colourFormat, width, height);
    Stage stage(&headless);
    const MeshHandle tower = stage.meshes.add("tower", cube(glm::vec4(1.0F)));
    place(&stage.registry, tower, glm::vec3(3.0F, 2.0F, 0.0F), glm::vec3(1.0F, 4.0F, 1.0F), true);

    const std::optional<lighting::ShadowBounds> origins = lighting::fitShadow(stage.registry, {}, {.margin = 1.0F});
    const std::optional<lighting::ShadowBounds> models = lighting::fitShadow(stage.registry, {}, {.margin = 1.0F, .meshes = &stage.meshes});
    BOOST_REQUIRE(stage.meshes.release(tower));
    const std::optional<lighting::ShadowBounds> released =
        lighting::fitShadow(stage.registry, {}, {.margin = 1.0F, .meshes = &stage.meshes});
    if (!origins || !models || !released) {
        BOOST_ERROR("two casters gave no fit");
        return;
    }

    // the crate stands at (0, 0.5, 0) and the tower at (3, 2, 0), so the centre is between them
    const float apart = glm::length(glm::vec3(1.5F, 0.75F, 0.0F));
    const float unit = std::sqrt(3.0F) / 2.0F;
    BOOST_CHECK_CLOSE(models->centre.x, 1.5F, 1e-3F);
    BOOST_CHECK_CLOSE(models->centre.y, 1.25F, 1e-3F);
    BOOST_CHECK_CLOSE(origins->radius, apart + 1.0F, 1e-3F);
    BOOST_CHECK_CLOSE(models->radius, apart + (4.0F * unit) + 1.0F, 1e-3F);
    BOOST_CHECK_CLOSE(released->radius, apart + unit + 1.0F, 1e-3F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
