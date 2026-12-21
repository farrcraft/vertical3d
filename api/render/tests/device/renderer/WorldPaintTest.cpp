/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Channels.h>
#include <api/image/Crop.h>
#include <api/image/Image.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/Quad.h>
#include <api/render/realtime/renderer/World.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/frame/Capture.h>
#include <api/render/tests/device/support/Headless.h>
#include <api/render/tests/device/support/Reference.h>

#include <vulkan/vulkan.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace canvas = v3d::render::realtime::canvas;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::resource::TextureHandle;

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
 * @return the corners of a rectangle standing in the plane z = 0.5, in pixels
 **/
canvas::World::Corners rect(float minX, float maxX, float minY, float maxY) {
    return canvas::World::Corners{
        glm::vec3(minX, minY, 0.5F),
        glm::vec3(maxX, minY, 0.5F),
        glm::vec3(maxX, maxY, 0.5F),
        glm::vec3(minX, maxY, 0.5F)
    };
}

/**
 * @return a target the size of the picture, with a pass into it that the world canvas draws
 *         through in pixels
 **/
boost::shared_ptr<RenderTarget> target(const v3d::test::Headless& headless) {
    return boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{ .width = kWidth, .height = kHeight, .colour = kColourFormat });
}

/**
 * @return a row of texels each of a different colour and a different partial alpha, stored
 *         straight
 **/
boost::shared_ptr<v3d::image::Image> partlyClear() {
    const boost::shared_ptr<v3d::image::Image> image = boost::make_shared<v3d::image::Image>(glm::uvec2(kWidth, 1), 32);
    for (unsigned int texel = 0; texel < kWidth; texel++) {
        (*image)[(texel * 4) + 0] = static_cast<unsigned char>(texel * 8);
        (*image)[(texel * 4) + 1] = static_cast<unsigned char>(255 - (texel * 8));
        (*image)[(texel * 4) + 2] = 128;
        (*image)[(texel * 4) + 3] = static_cast<unsigned char>((texel * 8) + 3);
    }
    return image;
}

/**
 * @return whether two pictures differ by at most one step in any channel
 **/
bool alike(v3d::image::Image& first, v3d::image::Image& second) {
    const std::size_t bytes = static_cast<std::size_t>(kWidth) * kHeight * 4;
    for (std::size_t byte = 0; byte < bytes; byte++) {
        if (std::abs(static_cast<int>(first.data()[byte]) - static_cast<int>(second.data()[byte])) > 1) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(world_paint_test)

/**
 * A part in each blend mode, and a part with a two-colour tint, over a ground that is yellow
 * above and blue below. Every channel is 0 or 1 and every part is opaque or wholly clear, so the
 * picture is exact on any driver.
 *
 * From the left, four pixels each: a normal magenta part covers the ground. An additive cyan
 * one adds to it, giving white and cyan. A multiply magenta one keeps red and blue. A screen red
 * one keeps yellow and gives magenta. The two-coloured part samples a texture of two white
 * columns, one black and one clear, one texel per pixel. Its light is green and its dark
 * magenta. It is green where the texture is white, magenta where it is black, and the ground
 * where it is clear.
 **/
BOOST_AUTO_TEST_CASE(each_blend_mode_and_a_two_colour_tint_draw_over_the_ground) {
    v3d::test::Headless headless(kColourFormat, kWidth, kHeight);

    std::array<unsigned char, static_cast<std::size_t>(kHeight) * 16> texels{};
    for (std::size_t row = 0; row < kHeight; row++) {
        const std::array<unsigned char, 16> columns{ 255, 255, 255, 255,  255, 255, 255, 255,  0, 0, 0, 255,  0, 0, 0, 0 };
        for (std::size_t byte = 0; byte < columns.size(); byte++) {
            texels[(row * columns.size()) + byte] = columns[byte];
        }
    }
    const TextureHandle sheet = headless.context->textures()->texture(texels.data(), 4, kHeight, 4).value();

    const float half = static_cast<float>(kHeight) / 2.0F;
    const float whole = static_cast<float>(kHeight);
    const glm::vec2 from(0.0F);
    const glm::vec2 to(1.0F);
    canvas::World world;
    world.quad(rect(0.0F, static_cast<float>(kWidth), 0.0F, half), glm::vec4(1.0F, 1.0F, 0.0F, 1.0F));
    world.quad(rect(0.0F, static_cast<float>(kWidth), half, whole), glm::vec4(0.0F, 0.0F, 1.0F, 1.0F));
    world.quad(rect(0.0F, 4.0F, 0.0F, whole), from, to, canvas::World::Paint{ .colour = glm::vec4(1.0F, 0.0F, 1.0F, 1.0F) }, TextureHandle());
    world.quad(rect(4.0F, 8.0F, 0.0F, whole), from, to,
        canvas::World::Paint{ .colour = glm::vec4(0.0F, 1.0F, 1.0F, 1.0F), .blend = canvas::World::Blend::Additive }, TextureHandle());
    world.quad(rect(8.0F, 12.0F, 0.0F, whole), from, to,
        canvas::World::Paint{ .colour = glm::vec4(1.0F, 0.0F, 1.0F, 1.0F), .blend = canvas::World::Blend::Multiply }, TextureHandle());
    world.quad(rect(12.0F, 16.0F, 0.0F, whole), from, to,
        canvas::World::Paint{ .colour = glm::vec4(1.0F, 0.0F, 0.0F, 1.0F), .blend = canvas::World::Blend::Screen }, TextureHandle());
    world.quad(rect(16.0F, 20.0F, 0.0F, whole), from, to,
        canvas::World::Paint{ .colour = glm::vec4(0.0F, 1.0F, 0.0F, 1.0F), .dark = glm::vec3(1.0F, 0.0F, 1.0F) }, sheet);

    const boost::shared_ptr<RenderTarget> drawn = target(headless);
    Frame frame;
    const boost::shared_ptr<Pass> pass = frame.pass("world");
    pass->target(drawn);
    pass->clearColour(glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    pass->camera(glm::mat4(1.0F), pixels());
    headless.context->worldQuads()->submit(world, pass.get());

    v3d::render::realtime::vulkan::frame::Capture capture(headless.device, headless.context->ring(), headless.logger);
    headless.draw(frame, *drawn, &capture);
    BOOST_CHECK(headless.silent());
    v3d::test::checkReference(&capture, "world_paint");
}

/**
 * A texture premultiplied when it is stored draws as its straight original does, within a step
 * of rounding, through the world canvas and through the 2D canvas. Each texel has a different
 * partial alpha, over a ground that is not black.
 **/
BOOST_AUTO_TEST_CASE(a_premultiplied_texture_draws_as_its_straight_original) {
    v3d::test::Headless headless(kColourFormat, kWidth, kHeight);

    const boost::shared_ptr<v3d::image::Image> straight = partlyClear();
    const boost::shared_ptr<v3d::image::Image> premultiplied = v3d::image::crop(*straight, 0, 0, kWidth, 1);
    v3d::image::premultiply(premultiplied.get());
    const TextureHandle straightTexture = headless.context->textures()->texture(straight).value();
    const TextureHandle premultipliedTexture = headless.context->textures()->texture(premultiplied).value();
    BOOST_TEST(!headless.context->textures()->premultiplied(straightTexture));
    BOOST_TEST(headless.context->textures()->premultiplied(premultipliedTexture));

    const glm::vec2 from(0.0F, 0.5F);
    const glm::vec2 to(1.0F, 0.5F);
    const glm::vec4 ground(0.2F, 0.4F, 0.6F, 1.0F);
    const auto worldPicture = [&](const TextureHandle& texture, const std::string& name) {
        canvas::World world;
        world.quad(rect(0.0F, static_cast<float>(kWidth), 0.0F, static_cast<float>(kHeight)), from, to, glm::vec4(1.0F, 1.0F, 1.0F, 0.75F), texture);
        const boost::shared_ptr<RenderTarget> drawn = target(headless);
        Frame frame;
        const boost::shared_ptr<Pass> pass = frame.pass("world");
        pass->target(drawn);
        pass->clearColour(ground);
        pass->camera(glm::mat4(1.0F), pixels());
        headless.context->worldQuads()->submit(world, pass.get());
        return headless.picture(frame, *drawn, "data_out/" + name + ".png");
    };
    const auto flatPicture = [&](const TextureHandle& texture, const std::string& name) {
        canvas::Canvas flat;
        flat.resize(glm::uvec2(kWidth, kHeight));
        flat.clear();
        flat.rect(glm::vec2(0.0F), glm::vec2(static_cast<float>(kWidth), static_cast<float>(kHeight)), from, to, glm::vec4(1.0F, 1.0F, 1.0F, 0.75F), texture);
        const boost::shared_ptr<RenderTarget> drawn = target(headless);
        Frame frame;
        const boost::shared_ptr<Pass> pass = frame.pass("flat");
        pass->target(drawn);
        pass->clearColour(ground);
        headless.context->quads()->submit(flat, pass.get());
        return headless.picture(frame, *drawn, "data_out/" + name + ".png");
    };

    const boost::shared_ptr<v3d::image::Image> worldStraight = worldPicture(straightTexture, "world_paint_straight");
    const boost::shared_ptr<v3d::image::Image> worldPremultiplied = worldPicture(premultipliedTexture, "world_paint_premultiplied");
    const boost::shared_ptr<v3d::image::Image> flatStraight = flatPicture(straightTexture, "flat_paint_straight");
    const boost::shared_ptr<v3d::image::Image> flatPremultiplied = flatPicture(premultipliedTexture, "flat_paint_premultiplied");
    BOOST_CHECK(headless.silent());
    BOOST_REQUIRE(worldStraight && worldPremultiplied && flatStraight && flatPremultiplied);
    BOOST_TEST(alike(*worldStraight, *worldPremultiplied));
    BOOST_TEST(alike(*flatStraight, *flatPremultiplied));
    // the two canvases blend alike, and the texture shows over the ground rather than replacing it
    BOOST_TEST(alike(*worldStraight, *flatStraight));
    BOOST_TEST(worldStraight->data()[2] != 128);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
