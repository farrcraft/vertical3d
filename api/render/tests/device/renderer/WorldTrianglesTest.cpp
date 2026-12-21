/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <array>
#include <cstddef>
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

/**
 * @return the texel at a column of the picture, in its middle row
 **/
glm::ivec4 at(v3d::image::Image& picture, uint32_t x) {
    const unsigned char* texel = picture.data() + (((static_cast<std::size_t>(kHeight / 2) * kWidth) + x) * 4);
    return glm::ivec4(texel[0], texel[1], texel[2], texel[3]);
}

BOOST_AUTO_TEST_SUITE(world_triangles_test)

/**
 * A strip of four triangles across the target samples the texture where its uvs put it.
 *
 * The texture is four texels in a row, two red and then two blue. The strip's uvs run from the
 * last texel's centre at the left of the target to the first's at the right, so the picture is
 * the texture reversed. Within a third of the target from either side every sample lies between
 * the centres of two texels of one colour, so linear filtering gives that colour exactly.
 **/
BOOST_AUTO_TEST_CASE(a_strip_samples_its_texture_where_its_uvs_put_it) {
    v3d::test::Headless headless(kColourFormat, kWidth, kHeight);

    const std::array<unsigned char, 16> texels{
        255, 0, 0, 255,  255, 0, 0, 255,  0, 0, 255, 255,  0, 0, 255, 255 };
    const v3d::render::realtime::resource::TextureHandle texture = headless.context->textures()->texture(texels.data(), 4, 1, 4).value();

    const auto width = static_cast<float>(kWidth);
    const auto height = static_cast<float>(kHeight);
    const std::array<canvas::World::Point, 6> points{ {
        { .position = glm::vec3(0.0F, 0.0F, 0.5F), .uv = glm::vec2(0.875F, 0.5F) },
        { .position = glm::vec3(0.0F, height, 0.5F), .uv = glm::vec2(0.875F, 0.5F) },
        { .position = glm::vec3(width / 2.0F, 0.0F, 0.5F), .uv = glm::vec2(0.5F, 0.5F) },
        { .position = glm::vec3(width / 2.0F, height, 0.5F), .uv = glm::vec2(0.5F, 0.5F) },
        { .position = glm::vec3(width, 0.0F, 0.5F), .uv = glm::vec2(0.125F, 0.5F) },
        { .position = glm::vec3(width, height, 0.5F), .uv = glm::vec2(0.125F, 0.5F) } } };
    const std::array<uint32_t, 12> strip{ 0, 2, 1,  1, 2, 3,  2, 4, 3,  3, 4, 5 };

    canvas::World world;
    world.triangles(points, strip, glm::vec4(1.0F), texture);

    const boost::shared_ptr<v3d::render::realtime::frame::RenderTarget> target = boost::make_shared<v3d::render::realtime::frame::RenderTarget>(*headless.context,
        v3d::render::realtime::frame::RenderTarget::Spec{ .width = kWidth, .height = kHeight, .colour = kColourFormat });
    v3d::render::realtime::frame::Frame frame;
    const boost::shared_ptr<v3d::render::realtime::frame::Pass> pass = frame.pass("world");
    pass->target(target);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    pass->camera(glm::mat4(1.0F), pixels());
    headless.context->worldQuads()->submit(world, pass.get());
    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *target, "data_out/world_triangles.png");

    BOOST_REQUIRE(picture);
    BOOST_CHECK(headless.silent());
    BOOST_TEST((at(*picture, 2) == glm::ivec4(0, 0, 255, 255)));
    BOOST_TEST((at(*picture, 8) == glm::ivec4(0, 0, 255, 255)));
    BOOST_TEST((at(*picture, 23) == glm::ivec4(255, 0, 0, 255)));
    BOOST_TEST((at(*picture, 29) == glm::ivec4(255, 0, 0, 255)));
    // the middle samples between the two colours, so the strip covered it
    const glm::ivec4 middle = at(*picture, 16);
    BOOST_CHECK_GT(middle.r, 0);
    BOOST_CHECK_GT(middle.b, 0);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
