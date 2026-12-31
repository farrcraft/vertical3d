/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Grade.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/memory/TextureFactory.h>
#include <api/render/tests/device/support/FloatScene.h>
#include <api/render/tests/device/support/Headless.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

using v3d::render::realtime::frame::DrawItem;
using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::FullScreen;
using v3d::render::realtime::renderer::Grade;
using v3d::render::realtime::resource::MaterialHandle;
using v3d::render::realtime::vulkan::memory::TextureFactory;
using v3d::test::FloatScene;

namespace {

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;

const uint32_t pushedShader[] =
#include "shaders/pushed.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

/** The light each channel of the steps takes, from black to well above white. **/
constexpr std::array<float, 8> steps = { 0.0F, 0.02F, 0.18F, 0.5F, 1.0F, 2.0F, 8.0F, 15.0F };

const uint32_t stepsWidth = 32;
const uint32_t stepsHeight = 16;

/** Every pairing of the steps in red, green and blue, scaled. **/
std::vector<float> stepped(float scale) {
    std::vector<float> texels;
    for (const float red : steps) {
        for (const float green : steps) {
            for (const float blue : steps) {
                texels.insert(texels.end(), { red * scale, green * scale, blue * scale, 1.0F });
            }
        }
    }
    return texels;
}

/** The table that turns every colour into its complement. **/
std::vector<uint8_t> inverting() {
    std::vector<uint8_t> texels = Grade::identity();
    for (std::size_t at = 0; at < texels.size(); at++) {
        if (at % 4 != 3) {
            texels[at] = static_cast<uint8_t>(255 - texels[at]);
        }
    }
    return texels;
}

/** A colour channel of a picture, by texel. **/
int channel(const v3d::image::Image& picture, std::size_t texel, std::size_t which) {
    return picture.data()[(texel * (picture.bpp() / 8)) + which];
}

/** The largest difference in any colour channel between two pictures of one size. **/
int largest(const v3d::image::Image& one, const v3d::image::Image& other) {
    int most = 0;
    for (std::size_t texel = 0; texel < static_cast<std::size_t>(one.width()) * one.height(); texel++) {
        for (std::size_t which = 0; which < 3; which++) {
            most = std::max(most, std::abs(channel(one, texel, which) - channel(other, texel, which)));
        }
    }
    return most;
}

BOOST_AUTO_TEST_SUITE(tone_grade_test)

/**
 * The push constants a full-screen draw is given reach its fragment stage. Two draws of one pass
 * each keep their own, and the second covers the first.
 **/
BOOST_AUTO_TEST_CASE(a_full_screen_draw_carries_its_push_constants) {
    const uint32_t size = 8;
    v3d::test::Headless headless(colourFormat, size, size);
    const boost::shared_ptr<RenderTarget> output = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = size, .height = size, .colour = colourFormat});
    FullScreen pushed(headless.context->services(), FullScreen::Spec{.name = "pushed",
        .fragment = std::vector<uint32_t>(std::begin(pushedShader), std::end(pushedShader)),
        .colour = colourFormat, .push = 4 * sizeof(float)});
    const MaterialHandle source = pushed.source({ headless.context->textures()->white() });

    std::array<float, 4> colour = { 0.0F, 1.0F, 0.0F, 1.0F };
    Frame frame;
    const boost::shared_ptr<Pass> drawn = frame.pass("pushed");
    drawn->target(output);
    pushed.submit(source, drawn.get(), std::as_bytes(std::span(colour)));
    colour = { 1.0F, 0.0F, 1.0F, 1.0F };
    pushed.submit(source, drawn.get(), std::as_bytes(std::span(colour)));
    // the draw holds a copy, so what it was given can change
    colour = { 0.0F, 0.0F, 0.0F, 1.0F };

    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *output, "data_out/full_screen_pushed.png");
    BOOST_CHECK(pushed.release(source));
    BOOST_TEST_REQUIRE(picture);
    BOOST_TEST(channel(*picture, 0, 0) == 255);
    BOOST_TEST(channel(*picture, 0, 1) == 0);
    BOOST_TEST(channel(*picture, 0, 2) == 255);
    BOOST_TEST(headless.silent());
}

/**
 * A draw given push constants of another size than the pass declared is refused, and so is a pass
 * that declares more than a draw carries, or a part of a word.
 **/
BOOST_AUTO_TEST_CASE(push_constants_of_the_wrong_size_are_refused) {
    const v3d::test::Headless headless(colourFormat, 8, 8);
    FullScreen::Spec spec{.name = "pushed", .fragment = std::vector<uint32_t>(std::begin(pushedShader), std::end(pushedShader)),
        .colour = colourFormat, .push = 4 * sizeof(float)};
    const FullScreen pushed(headless.context->services(), spec);
    const std::array<float, 2> half = { 1.0F, 1.0F };
    BOOST_CHECK_THROW(pushed.item(MaterialHandle()), std::runtime_error);
    BOOST_CHECK_THROW(pushed.item(MaterialHandle(), std::as_bytes(std::span(half))), std::runtime_error);

    spec.push = static_cast<uint32_t>(DrawItem::pushCapacity) + 4;
    BOOST_CHECK_THROW(FullScreen(headless.context->services(), spec), std::runtime_error);
    spec.push = 6;
    BOOST_CHECK_THROW(FullScreen(headless.context->services(), spec), std::runtime_error);
    BOOST_TEST(headless.silent());
}

/**
 * A flat picture with no room for every slice of a volume is refused before anything is copied.
 **/
BOOST_AUTO_TEST_CASE(a_picture_too_small_for_its_slices_is_refused) {
    const v3d::test::Headless headless(colourFormat, 8, 8);
    const RenderTarget slices(*headless.context, RenderTarget::Spec{.width = 32, .height = 8, .colour = colourFormat});
    const TextureFactory factory(headless.device, headless.context->uploader());
    BOOST_CHECK_THROW(factory.volume(slices.texture().image, VkExtent3D{8, 8, 5}), std::runtime_error);
    BOOST_CHECK_THROW(factory.volume(slices.texture().image, VkExtent3D{8, 8, 0}), std::runtime_error);
    BOOST_TEST(headless.silent());
}

/**
 * A stop of exposure doubles a scene's light, and one below 0 halves it. A power of two scales a
 * float exactly, so a scene at 3 stops is the same bytes as one of 8 times the light at none.
 **/
BOOST_AUTO_TEST_CASE(an_exposure_scales_a_float_scenes_light) {
    v3d::test::Headless headless(colourFormat, stepsWidth, stepsHeight);
    FloatScene plain(&headless, stepped(1.0F), stepsWidth, stepsHeight);
    FloatScene bright(&headless, stepped(8.0F), stepsWidth, stepsHeight);
    Grade graded(headless.context->services(), Grade::Spec{.colour = colourFormat});
    const MaterialHandle plainSource = graded.source(*plain.target());
    const MaterialHandle brightSource = graded.source(*bright.target());

    const auto plainShown = plain.graded(graded, plainSource, {.path = "data_out/tone_plain.png"});
    const auto brightShown = bright.graded(graded, brightSource, {.path = "data_out/tone_bright.png"});
    const auto raised = plain.graded(graded, plainSource, {.exposure = 3.0F, .path = "data_out/tone_raised.png"});
    const auto lowered = bright.graded(graded, brightSource, {.exposure = -3.0F, .path = "data_out/tone_lowered.png"});
    BOOST_TEST_REQUIRE((plainShown && brightShown && raised && lowered));
    BOOST_TEST(largest(*raised, *brightShown) == 0);
    BOOST_TEST(largest(*lowered, *plainShown) == 0);
    BOOST_TEST(largest(*raised, *plainShown) > 50);
    BOOST_TEST(headless.silent());
}

/**
 * The grade's table is looked up by the value the tone map shows, for either kind of output: an
 * inverting table gives the complement of the picture the identity gives. The table is replaced
 * under the source, so a float source is bound to the new one too.
 **/
BOOST_AUTO_TEST_CASE(an_inverting_table_inverts_the_tone_mapped_picture) {
    v3d::test::Headless headless(colourFormat, stepsWidth, stepsHeight);
    FloatScene scene(&headless, stepped(1.0F), stepsWidth, stepsHeight);
    for (const VkFormat output : { colourFormat, VK_FORMAT_R8G8B8A8_SRGB }) {
        const bool encodes = output != colourFormat;
        Grade graded(headless.context->services(), Grade::Spec{.colour = output});
        const MaterialHandle source = graded.source(*scene.target());
        const auto shown = scene.graded(graded, source,
            {.format = output, .path = encodes ? "data_out/tone_identity_srgb.png" : "data_out/tone_identity.png"});
        BOOST_TEST_REQUIRE(graded.replace(inverting()));
        const auto inverted = scene.graded(graded, source,
            {.format = output, .path = encodes ? "data_out/tone_inverted_srgb.png" : "data_out/tone_inverted.png"});
        BOOST_TEST_REQUIRE((shown && inverted));

        int most = 0;
        for (std::size_t texel = 0; texel < static_cast<std::size_t>(stepsWidth) * stepsHeight; texel++) {
            for (std::size_t which = 0; which < 3; which++) {
                most = std::max(most, std::abs(255 - channel(*shown, texel, which) - channel(*inverted, texel, which)));
            }
        }
        BOOST_TEST_MESSAGE("the inverted picture missed the complement by at most " << most);
        BOOST_TEST(most <= 1);
    }
    BOOST_TEST(headless.silent());
}

/**
 * Light that is not a number, or is below 0, is shown as black is, a channel at a time. Light past
 * the top of the tone table is shown as the top.
 **/
BOOST_AUTO_TEST_CASE(light_a_screen_cannot_show_is_bounded) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinite = std::numeric_limits<float>::infinity();
    // the light in each even texel is shown as the light in the odd one after it
    const std::vector<float> light = {
        nan, nan, nan, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F,
        -1.0F, -0.001F, -infinite, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F,
        nan, 0.5F, 0.5F, 1.0F, 0.0F, 0.5F, 0.5F, 1.0F,
        0.5F, -2.0F, nan, 1.0F, 0.5F, 0.0F, 0.0F, 1.0F,
        infinite, infinite, infinite, 1.0F, 128.0F, 128.0F, 128.0F, 1.0F,
        1000.0F, 0.5F, 0.5F, 1.0F, 128.0F, 0.5F, 0.5F, 1.0F };
    const uint32_t width = static_cast<uint32_t>(light.size() / 4);
    v3d::test::Headless headless(colourFormat, width, 1);
    FloatScene scene(&headless, light, width, 1);
    Grade graded(headless.context->services(), Grade::Spec{.colour = colourFormat});
    const auto picture = scene.graded(graded, graded.source(*scene.target()), {.path = "data_out/tone_bounded.png"});
    BOOST_TEST_REQUIRE(picture);
    for (std::size_t texel = 0; texel < width; texel += 2) {
        for (std::size_t which = 0; which < 3; which++) {
            BOOST_TEST(channel(*picture, texel, which) == channel(*picture, texel + 1, which),
                "channel " << which << " of texel " << texel << " is " << channel(*picture, texel, which) << " and not "
                    << channel(*picture, texel + 1, which));
        }
    }
    for (std::size_t which = 0; which < 3; which++) {
        BOOST_TEST(channel(*picture, 0, which) == 0);
        BOOST_TEST(channel(*picture, 8, which) == 255);
    }
    BOOST_TEST(headless.silent());
}

/**
 * The tone table is made for the first float source and not before, and one serves every grade of
 * a context. A grade that goes leaves it for the next.
 **/
BOOST_AUTO_TEST_CASE(one_tone_table_is_made_for_the_first_float_source) {
    const uint32_t size = 8;
    v3d::test::Headless headless(colourFormat, size, size);
    const RenderTarget encoded(*headless.context, RenderTarget::Spec{.width = size, .height = size, .colour = VK_FORMAT_R8G8B8A8_SRGB});
    const RenderTarget light(*headless.context, RenderTarget::Spec{.width = size, .height = size, .colour = VK_FORMAT_R16G16B16A16_SFLOAT});
    const auto textures = [&headless]() { return headless.context->resources()->textureCount(); };
    const auto finish = [&headless]() {
        for (uint32_t frame = 0; frame <= headless.context->ring()->framesInFlight(); frame++) {
            headless.submit(headless.context->ring()->begin());
        }
        headless.context->ring()->waitIdle();
    };
    const std::size_t before = textures();
    {
        Grade first(headless.context->services(), Grade::Spec{.colour = colourFormat});
        BOOST_CHECK(first.source(encoded).valid());
        // the grade's table and the scene
        BOOST_TEST(textures() == before + 2);
        BOOST_CHECK(first.source(light).valid());
        // the float scene and the tone table
        BOOST_TEST(textures() == before + 4);
    }
    finish();
    BOOST_TEST(textures() == before + 1);
    {
        Grade second(headless.context->services(), Grade::Spec{.colour = colourFormat});
        BOOST_CHECK(second.source(light).valid());
        BOOST_TEST(textures() == before + 3);
    }
    finish();
    BOOST_TEST(textures() == before + 1);
    BOOST_TEST(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
