/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Track.h>
#include <api/asset/Manager.h>
#include <api/ecs/component/Emitter.h>
#include <api/ecs/effect/Particle.h>
#include <api/image/Image.h>
#include <api/render/realtime/canvas/DepthOrder.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/component/Particles.h>
#include <api/render/realtime/entity/Billboard.h>
#include <api/render/realtime/entity/Particles.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/lighting/LitScene.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::render::realtime::canvas::World;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::lighting::LitScene;
using v3d::render::realtime::resource::MeshRegistry;

namespace {

const VkFormat outputFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t size = 16;

/** One spark, and the exposure it is shown at. **/
struct Spark final {
    World::Blend blend = World::Blend::Normal;
    float light = 1.0F;     /**< how many times white it is **/
    float exposure = 0.0F;  /**< the shot's, in stops **/
};

/**
 * Draw one spark over the middle of an empty float scene, in the lit pass, and read the graded
 * picture back.
 **/
boost::shared_ptr<v3d::image::Image> draw(v3d::test::Headless* headless, const Spark& spark, const std::string& path) {
    entt::registry registry;
    const entt::entity entity = registry.create();
    v3d::ecs::component::Emitter& emitter = registry.emplace<v3d::ecs::component::Emitter>(entity);
    emitter.description.colour = v3d::animation::Track<glm::vec4>(glm::vec4(glm::vec3(spark.light), 1.0F));
    // the camera is clip space, so a particle of size 1 covers the middle half of each axis
    const glm::vec3 middle(0.0F, 0.0F, 0.5F);
    emitter.state.particles.push_back(v3d::ecs::effect::Particle{
        .position = middle, .previous = middle, .velocity = glm::vec3(0.0F), .age = 0.0F, .lifetime = 1.0F, .phase = 0.0F});
    v3d::render::realtime::component::Particles look;
    look.blend = spark.blend;
    registry.emplace<v3d::render::realtime::component::Particles>(entity, look);

    v3d::render::realtime::canvas::DepthOrder order;
    v3d::render::realtime::entity::particles(registry, 1.0F, v3d::render::realtime::entity::Billboard{}, &order);
    World sparks;
    order.into(&sparks);

    LitScene scene(*headless->context,
        LitScene::Spec{.width = size, .height = size, .colour = VK_FORMAT_R16G16B16A16_SFLOAT, .output = outputFormat, .shadowTexels = 0});
    v3d::render::realtime::renderer::World quads(headless->context->services(),
        v3d::render::realtime::renderer::World::Spec{.colour = scene.target().format(), .depth = scene.target().depthFormat()});
    const MeshRegistry meshes(headless->logger, headless->context, boost::make_shared<v3d::asset::Manager>(V3D_ASSET_FIXTURES, headless->logger));
    const boost::shared_ptr<RenderTarget> output = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = size, .height = size, .colour = outputFormat});
    Frame frame;
    const boost::shared_ptr<Pass> into = frame.pass("grade");
    into->target(output);
    quads.submit(sparks, scene.draw(&frame, into.get(), registry, meshes, LitScene::Shot{.exposure = spark.exposure}));
    return headless->picture(frame, *output, path);
}

/** The green at the middle of a picture. **/
int middle(const v3d::image::Image& picture) {
    const std::size_t texel = (static_cast<std::size_t>(size / 2) * size) + (size / 2);
    return picture.data()[(texel * (picture.bpp() / 8)) + 1];
}

BOOST_AUTO_TEST_SUITE(lit_spark_test)

/**
 * A spark at 8 times white, shown at 3 stops below, is a white spark shown at 0 stops: the same
 * picture to the byte, in each blend mode sparks and glows use. At one exposure the bright spark
 * is the brighter.
 *
 * A device that cannot blend from two colours holds a screened spark at white, so screen is left
 * out there.
 **/
BOOST_AUTO_TEST_CASE(a_bright_spark_at_a_low_exposure_is_a_white_one) {
    v3d::test::Headless headless(outputFormat, size, size);
    const std::array<std::pair<World::Blend, std::string>, 3> modes = {
        std::pair(World::Blend::Normal, std::string("normal")), std::pair(World::Blend::Additive, std::string("additive")),
        std::pair(World::Blend::Screen, std::string("screen"))};
    for (const auto& [blend, name] : modes) {
        if (blend == World::Blend::Screen && !headless.device->dualSourceBlend()) {
            BOOST_TEST_MESSAGE("the device does not blend from two colours");
            continue;
        }
        BOOST_TEST_CONTEXT(name) {
            const auto white = draw(&headless, {.blend = blend}, "data_out/lit_spark_" + name + "_white.png");
            const auto bright = draw(&headless, {.blend = blend, .light = 8.0F}, "data_out/lit_spark_" + name + "_bright.png");
            const auto lowered = draw(&headless, {.blend = blend, .light = 8.0F, .exposure = -3.0F}, "data_out/lit_spark_" + name + "_lowered.png");
            BOOST_TEST_REQUIRE((white && bright && lowered));
            BOOST_TEST_MESSAGE("white " << middle(*white) << ", bright " << middle(*bright) << ", lowered " << middle(*lowered));
            BOOST_TEST(middle(*white) > 100);
            BOOST_TEST(middle(*bright) > middle(*white) + 20);
            BOOST_TEST(std::equal(white->data(), white->data() + white->size(), lowered->data(), lowered->data() + lowered->size()));
        }
    }
    BOOST_TEST(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
