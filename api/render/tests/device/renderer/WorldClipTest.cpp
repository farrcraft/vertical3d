/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/PolygonClip.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Reference.h>

#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace canvas = v3d::render::realtime::canvas;

const VkFormat kColourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t kWidth = 32;
const uint32_t kHeight = 16;

/**
 * A projection measuring the world in pixels of the target.
 **/
glm::mat4 pixels() {
    glm::mat4 projection(1.0F);
    projection[0][0] = 2.0F / static_cast<float>(kWidth);
    projection[1][1] = 2.0F / static_cast<float>(kHeight);
    projection[3][0] = -1.0F;
    projection[3][1] = -1.0F;
    return projection;
}

BOOST_AUTO_TEST_SUITE(world_clip_test)

/**
 * A part clipped to the inside of an L and another clipped to its outside fill the target between
 * them, each on its own side of the L's edge.
 *
 * The L is concave, so it is cut into convex pieces. Its edges lie on pixel boundaries and both
 * parts are opaque, so every pixel is wholly one colour and the picture is the same on any
 * driver. The cuts inside the L meet along edges that do not lie on pixel boundaries, but the
 * triangles either side of such an edge are one colour, so no pixel depends on which covers it.
 **/
BOOST_AUTO_TEST_CASE(a_part_is_clipped_inside_and_outside_a_concave_polygon) {
    v3d::test::Headless headless(kColourFormat, kWidth, kHeight);

    const auto width = static_cast<float>(kWidth);
    const auto height = static_cast<float>(kHeight);
    const canvas::World::Corners whole{ glm::vec3(0.0F, 0.0F, 0.5F), glm::vec3(width, 0.0F, 0.5F), glm::vec3(width, height, 0.5F),
        glm::vec3(0.0F, height, 0.5F) };
    const std::array<glm::vec2, 6> ell{ glm::vec2(0.0F, 0.0F), glm::vec2(24.0F, 0.0F), glm::vec2(24.0F, 8.0F), glm::vec2(8.0F, 8.0F),
        glm::vec2(8.0F, 16.0F), glm::vec2(0.0F, 16.0F) };

    canvas::World world;
    BOOST_REQUIRE(world.clip(ell, v3d::animation::rig::PolygonClip::Keep::Inside));
    world.quad(whole, glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
    BOOST_REQUIRE(world.clip(ell, v3d::animation::rig::PolygonClip::Keep::Outside));
    world.quad(whole, glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    world.unclip();

    const boost::shared_ptr<v3d::render::realtime::frame::RenderTarget> target = boost::make_shared<v3d::render::realtime::frame::RenderTarget>(*headless.context,
        v3d::render::realtime::frame::RenderTarget::Spec{ .width = kWidth, .height = kHeight, .colour = kColourFormat });
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("world");
    pass->target(target);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    pass->camera(glm::mat4(1.0F), pixels());
    headless.context->worldQuads()->submit(world, pass.get());

    v3d::render::realtime::vulkan::frame::Capture capture(headless.device, headless.context->ring(), headless.logger);
    headless.draw(frame, *target, &capture);
    BOOST_CHECK(headless.silent());
    v3d::test::checkReference(&capture, "world_clip");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
