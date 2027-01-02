/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Light.h>

#include <vulkan/vulkan.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/epsilon.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/vector_relational.hpp>

using v3d::render::realtime::canvas::World;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::resource::TextureHandle;

namespace {

const VkFormat floatFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
const uint32_t size = 4;

/** What a picture's channel of 255 stands for, so each unit of light is 15 steps of it. **/
const float top = 17.0F;

/** What is behind each quad: no channel is above white. **/
constexpr glm::vec3 behind(0.2F, 0.4F, 1.0F);

/** A quad far above white, one below it, and one above it over what is white already. **/
constexpr glm::vec3 source(8.0F, 0.4F, 2.0F);

/** What a blend leaves of the source over what is behind it, worked out by hand. **/
struct Expected final {
    World::Blend blend;
    std::string name;
    glm::vec3 whole;  /**< at an alpha of 1 **/
    glm::vec3 half;   /**< at an alpha of a half **/
};

/**
 * Put a quad of the source colour over what is behind it in a floating-point target, and read the
 * light that leaves.
 *
 * @param alpha the quad's alpha
 * @param dark whether the quad is drawn by the two-colour pipelines. Its texture is white, so
 *        its colour is the same either way
 **/
glm::vec3 blended(v3d::test::Headless* headless, World::Blend blend, float alpha, bool dark) {
    const boost::shared_ptr<RenderTarget> target = boost::make_shared<RenderTarget>(*headless->context,
        RenderTarget::Spec{.width = size, .height = size, .colour = floatFormat});
    World canvas;
    World::Paint paint{.colour = glm::vec4(source, alpha), .blend = blend};
    if (dark) {
        paint.dark = glm::vec3(0.0F);
    }
    // the whole of clip space, since the pass has no camera
    canvas.quad({glm::vec3(-1.0F, -1.0F, 0.5F), glm::vec3(1.0F, -1.0F, 0.5F), glm::vec3(1.0F, 1.0F, 0.5F), glm::vec3(-1.0F, 1.0F, 0.5F)},
        glm::vec2(0.0F), glm::vec2(1.0F), paint, TextureHandle());

    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("light");
    pass->target(target);
    pass->clearColour(glm::vec4(behind, 1.0F));
    headless->context->worldQuads()->submit(canvas, pass.get());
    const boost::shared_ptr<v3d::image::Image> picture =
        v3d::test::readLight(headless, &frame, target, {.scale = 1.0F / top, .path = "data_out/world_light.png"});
    BOOST_TEST_REQUIRE(static_cast<bool>(picture));
    const unsigned char* texel = picture->data() + (((static_cast<std::size_t>(size / 2) * size) + (size / 2)) * 4);
    return glm::vec3(texel[0], texel[1], texel[2]) * (top / 255.0F);
}

/** Whether light read back is what was worked out, to a step of the picture. **/
bool near(const glm::vec3& light, const glm::vec3& expected) {
    return glm::all(glm::epsilonEqual(light, expected, top / 255.0F));
}

BOOST_AUTO_TEST_SUITE(world_light_test)

/**
 * Each blend mode in a floating-point target, for a source above white and one below it, against
 * values worked out by hand. The two-colour pipelines give the same.
 *
 * A device that cannot blend from two colours holds a screened quad at white.
 **/
BOOST_AUTO_TEST_CASE(each_blend_keeps_light_above_white) {
    v3d::test::Headless headless(floatFormat, size, size);
    const bool kept = headless.device->dualSourceBlend();
    BOOST_TEST_MESSAGE("the device " << (kept ? "blends" : "does not blend") << " from two colours");
    const std::array<Expected, 4> modes = {
        // source a + behind (1 - a)
        Expected{World::Blend::Normal, "normal", glm::vec3(8.0F, 0.4F, 2.0F), glm::vec3(4.1F, 0.4F, 1.5F)},
        // source a + behind
        Expected{World::Blend::Additive, "additive", glm::vec3(8.2F, 0.8F, 3.0F), glm::vec3(4.2F, 0.6F, 2.0F)},
        // source a behind + behind (1 - a)
        Expected{World::Blend::Multiply, "multiply", glm::vec3(1.6F, 0.16F, 2.0F), glm::vec3(0.9F, 0.28F, 1.5F)},
        // source a + behind (1 - source a), with what scales behind held between 0 and 1
        Expected{World::Blend::Screen, "screen", kept ? glm::vec3(8.0F, 0.64F, 2.0F) : glm::vec3(1.0F, 0.64F, 1.0F),
            kept ? glm::vec3(4.0F, 0.52F, 1.0F) : glm::vec3(1.0F, 0.52F, 1.0F)}
    };
    for (const Expected& mode : modes) {
        for (const bool dark : { false, true }) {
            const glm::vec3 whole = blended(&headless, mode.blend, 1.0F, dark);
            const glm::vec3 half = blended(&headless, mode.blend, 0.5F, dark);
            BOOST_TEST_CONTEXT(mode.name << (dark ? ", two-coloured" : "") << ", whole " << whole.x << " " << whole.y << " " << whole.z
                << ", half " << half.x << " " << half.y << " " << half.z) {
                BOOST_TEST(near(whole, mode.whole));
                BOOST_TEST(near(half, mode.half));
                // red and blue are above white, and take no light away
                BOOST_TEST(whole.x >= behind.x);
                BOOST_TEST(half.x >= behind.x);
                BOOST_TEST(whole.z >= behind.z);
                BOOST_TEST(half.z >= behind.z);
            }
        }
    }
    BOOST_TEST(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
