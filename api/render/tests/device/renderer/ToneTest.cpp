/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/memory/TextureFactory.h>
#include <api/render/tests/device/support/Headless.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::FullScreen;
using v3d::render::realtime::resource::MaterialHandle;
using v3d::render::realtime::resource::TextureHandle;
using v3d::render::realtime::vulkan::memory::TextureFactory;

namespace {

const VkFormat errorFormat = VK_FORMAT_R8G8B8A8_UNORM;

const uint32_t fillShader[] =
#include "shaders/tone_fill.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

const uint32_t directShader[] =
#include "shaders/tone_direct.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t lookupShader[] =
#include "shaders/tone_lookup.frag.inc"
;  // NOLINT(whitespace/semicolon)

/** What tone_error.frag scales a difference by: a whole channel is this many steps of 255. **/
const float errorRange = 8.0F;

/** The brightest light the table holds, TONE_TOP in tone/shaper.glsl. **/
const float top = 128.0F;

/** The kinds of light the cases cover, each a band of the picture the colours are laid out in. **/
constexpr std::array<const char*, 6> kinds = { "greys", "any colour", "saturated colours", "colours near pure blue", "colours up to white", "the brightest light" };

const uint32_t width = 512;
const uint32_t rowsPerKind = 64;
constexpr uint32_t height = rowsPerKind * static_cast<uint32_t>(std::size(kinds));

/** Light spread evenly over the 16 stops below the top, with black at 0. **/
float spread(float at) {
    return at == 0.0F ? 0.0F : top * std::exp2(16.0F * (at - 1.0F));
}

/** Light of each kind, four floats to a colour. The engine gives the same numbers everywhere. **/
std::vector<float> lights() {
    // NOLINTNEXTLINE(bugprone-random-generator-seed) - every run draws the same colours
    std::mt19937 engine(7);
    const auto next = [&engine]() { return static_cast<float>(engine() >> 8U) / 16777216.0F; };
    const uint32_t each = width * rowsPerKind;
    std::vector<float> texels;
    texels.reserve(static_cast<std::size_t>(each) * std::size(kinds) * 4);
    for (std::size_t kind = 0; kind < std::size(kinds); kind++) {
        for (uint32_t i = 0; i < each; i++) {
            glm::vec3 light(spread(next()), spread(next()), spread(next()));
            if (kind == 0) {
                light = glm::vec3(spread(static_cast<float>(i) / static_cast<float>(each - 1)));
            } else if (kind == 2) {
                // one channel dark, and another dark in half of them
                const int dark = static_cast<int>(i % 3);
                light[dark] *= 0.002F;
                light[(dark + 1) % 3] *= (i & 1U) == 0 ? 0.0F : 1.0F;
            } else if (kind == 3) {
                light = glm::vec3(0.3F * next() * next(), 0.1F * next() * next(), 1.0F + (2.0F * next()));
            } else if (kind == 4) {
                light = glm::vec3(next(), next(), next());
            } else if (kind == 5) {
                light[static_cast<int>(i % 3)] = top;
            }
            texels.insert(texels.end(), { light.r, light.g, light.b, 1.0F });
        }
    }
    return texels;
}

/** What moya writes for each colour, through ACEScg and the default view, as display values. **/
std::vector<float> answers(std::vector<float> texels) {
    const v3d::colour::Config config;
    const std::string screen = config.defaultDisplay();
    const std::size_t count = texels.size() / 4;
    config.input("lin_rec709_scene").value().apply(texels.data(), count, 4);
    config.display(screen, config.defaultView(screen)).value().apply(texels.data(), count, 4);
    std::ranges::transform(texels, texels.begin(), [](float value) { return std::clamp(value, 0.0F, 1.0F); });
    return texels;
}

/**
 * Show each colour on the device, and find how far each kind is from OpenColorIO's answer.
 *
 * @param table whether the colours are looked up in a table the device fills first, rather than
 *        put through the shader that fills it
 * @param path where the picture of the differences is written
 * @return the largest difference in any channel for each kind, in steps of 255
 **/
std::vector<float> errors(bool table, const std::string& path) {
    const std::vector<float> scene = lights();
    const std::vector<float> wanted = answers(scene);

    v3d::test::Headless headless(errorFormat, width, height);
    const auto& services = headless.context->services();
    const auto upload = [&headless](const std::vector<float>& texels) {
        return headless.context->textures()->texture(TextureFactory::Texels{.data = texels.data(), .width = width, .height = height}).value();
    };
    std::vector<TextureHandle> sources = { upload(scene), upload(wanted) };

    const boost::shared_ptr<RenderTarget> entries = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = 2048, .height = 1024, .colour = VK_FORMAT_R16G16B16A16_SFLOAT});
    const boost::shared_ptr<RenderTarget> output = boost::make_shared<RenderTarget>(*headless.context,
        RenderTarget::Spec{.width = width, .height = height, .colour = errorFormat});

    FullScreen fill(services, FullScreen::Spec{.name = "tone fill",
        .fragment = std::vector<uint32_t>(std::begin(fillShader), std::end(fillShader)),
        .colour = VK_FORMAT_R16G16B16A16_SFLOAT});
    // the fill reads nothing, and a full-screen pass is given at least one image
    const MaterialHandle nothing = fill.source({ sources.front() });

    std::vector<uint32_t> fragment(std::begin(directShader), std::end(directShader));
    if (table) {
        fragment.assign(std::begin(lookupShader), std::end(lookupShader));
        sources.push_back(headless.context->textures()->texture(*entries));
    }
    FullScreen compare(services, FullScreen::Spec{.name = "tone error",
        .fragment = fragment,
        .sources = static_cast<uint32_t>(sources.size()),
        .colour = errorFormat});
    const MaterialHandle compared = compare.source(sources);

    Frame frame;
    if (table) {
        const boost::shared_ptr<Pass> filled = frame.pass("fill");
        filled->target(entries);
        fill.submit(nothing, filled.get());
    }
    const boost::shared_ptr<Pass> shown = frame.pass("compare");
    shown->target(output);
    if (table) {
        shown->reads(entries);
    }
    compare.submit(compared, shown.get());

    const boost::shared_ptr<v3d::image::Image> picture = headless.picture(frame, *output, path);
    compare.release(compared);
    fill.release(nothing);
    for (const TextureHandle& source : sources) {
        headless.context->textures()->release(source);
    }
    BOOST_TEST_REQUIRE(picture);

    const std::size_t channels = picture->bpp() / 8;
    std::vector<float> worst(std::size(kinds), 0.0F);
    for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(width) * height; pixel++) {
        float& most = worst[pixel / (static_cast<std::size_t>(width) * rowsPerKind)];
        for (std::size_t channel = 0; channel < 3; channel++) {
            most = std::max(most, static_cast<float>(picture->data()[(pixel * channels) + channel]) * errorRange / 255.0F);
        }
    }
    return worst;
}

BOOST_AUTO_TEST_SUITE(tone_test)

// the shader that fills the tone table is OpenColorIO's own, so a device has to give its answer
BOOST_AUTO_TEST_CASE(the_tone_shader_gives_opencolorios_answer_test) {
    const std::vector<float> worst = errors(false, "tone_direct.png");
    for (std::size_t kind = 0; kind < std::size(kinds); kind++) {
        BOOST_TEST_MESSAGE(kinds[kind] << ": " << worst[kind] << " of 255");
        BOOST_TEST(worst[kind] <= 0.5F, kinds[kind] << " are up to " << worst[kind] << " of 255 away");
    }
}

// a scene's light falls between the table's entries, and what the table gives there has to stay
// within 4 of 255 of what moya writes
BOOST_AUTO_TEST_CASE(light_between_the_tone_tables_entries_is_within_its_tolerance_test) {
    const std::vector<float> worst = errors(true, "tone_lookup.png");
    for (std::size_t kind = 0; kind < std::size(kinds); kind++) {
        BOOST_TEST_MESSAGE(kinds[kind] << ": " << worst[kind] << " of 255");
        BOOST_TEST(worst[kind] <= 4.0F, kinds[kind] << " are up to " << worst[kind] << " of 255 away");
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
