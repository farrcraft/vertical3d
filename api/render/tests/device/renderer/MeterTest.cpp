/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Meter.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/tests/device/support/FloatScene.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::renderer::FullScreen;
using v3d::render::realtime::renderer::Meter;
using v3d::render::realtime::resource::MaterialHandle;
using v3d::render::realtime::resource::TextureHandle;
using v3d::test::FloatScene;

namespace {

const VkFormat byteFormat = VK_FORMAT_R8G8B8A8_UNORM;
const VkFormat floatFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

const uint32_t bitsShader[] =
#include "shaders/bits.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

const uint32_t pushedShader[] =
#include "shaders/pushed.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

/** The exposure an average of white asks for: the logarithm of middle grey, 0.18. **/
const float whiteGoal = std::log2(0.18F);

/** Grey light 5 stops below white and 5 above, and the exposure each asks for. **/
const float dim = 1.0F / 32.0F;
const float bright = 32.0F;
const float dimGoal = whiteGoal + 5.0F;
const float brightGoal = whiteGoal - 5.0F;

/** How far an exposure may be from one worked out by hand, in stops. **/
const float tolerance = 0.001F;

/**
 * Reads the exposure a frame leaves in a meter's target. Declare it after the Headless.
 **/
class Reader final {
 public:
    Reader(v3d::test::Headless* headless, const boost::shared_ptr<RenderTarget>& exposure) :
        headless_(headless),
        exposure_(exposure),
        bytes_(boost::make_shared<RenderTarget>(*headless->context, RenderTarget::Spec{.width = 4, .height = 1, .colour = byteFormat})),
        bits_(headless->context->services(), FullScreen::Spec{.name = "bits",
            .fragment = std::vector<uint32_t>(std::begin(bitsShader), std::end(bitsShader)), .colour = byteFormat}) {
        for (uint32_t slot = 0; slot < exposure_->images(); slot++) {
            textures_.push_back(headless_->context->textures()->texture(*exposure_, slot));
            sources_.push_back(bits_.source({ textures_.back() }));
        }
    }

    ~Reader() {
        for (std::size_t slot = 0; slot < sources_.size(); slot++) {
            bits_.release(sources_[slot]);
            headless_->context->textures()->release(textures_[slot]);
        }
    }

    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    /** Draw the frame, and return the exposure it leaves. **/
    float read(Frame* frame) {
        const boost::shared_ptr<Pass> pass = frame->pass("bits");
        pass->target(bytes_);
        pass->reads(exposure_);
        bits_.submit(sources_[exposure_->current()], pass.get());
        const boost::shared_ptr<v3d::image::Image> picture = headless_->picture(*frame, *bytes_, "data_out/meter_bits.png");
        frame->reset();
        BOOST_REQUIRE(picture);
        uint32_t bits = 0;
        for (std::size_t byte = 0; byte < 4; byte++) {
            bits |= static_cast<uint32_t>(picture->data()[byte * (picture->bpp() / 8)]) << (8 * byte);
        }
        return std::bit_cast<float>(bits);
    }

 private:
    v3d::test::Headless* headless_;
    boost::shared_ptr<RenderTarget> exposure_;
    boost::shared_ptr<RenderTarget> bytes_;
    FullScreen bits_;
    std::vector<TextureHandle> textures_;
    std::vector<MaterialHandle> sources_;
};

/**
 * A scene of one grey, which each frame chooses, and the exposure that follows it.
 **/
struct Followed final {
    explicit Followed(v3d::test::Headless* device) :
        headless(device),
        scene(boost::make_shared<RenderTarget>(*device->context, RenderTarget::Spec{.width = 40, .height = 24, .colour = floatFormat})),
        fill(device->context->services(), FullScreen::Spec{.name = "grey",
            .fragment = std::vector<uint32_t>(std::begin(pushedShader), std::end(pushedShader)), .colour = floatFormat, .push = 4 * sizeof(float)}),
        nothing(fill.source({ device->context->textures()->white() })),
        meter(device->context->services(), scene, "grey"),
        reader(device, meter.exposure()) {
    }

    ~Followed() {
        fill.release(nothing);
    }

    Followed(const Followed&) = delete;
    Followed& operator=(const Followed&) = delete;

    /** Build a frame of the scene in one grey. **/
    void build(float light, const Meter::Follow& follow, float offset = 0.0F) {
        const std::array<float, 4> colour = { light, light, light, 1.0F };
        const boost::shared_ptr<Pass> pass = frame.pass("grey");
        pass->target(scene);
        fill.submit(nothing, pass.get(), std::as_bytes(std::span(colour)));
        meter.submit(&frame, follow, offset);
    }

    /** Draw one frame, and return the exposure it leaves. **/
    float draw(float light, const Meter::Follow& follow, float offset = 0.0F) {
        build(light, follow, offset);
        return reader.read(&frame);
    }

    v3d::test::Headless* headless;
    boost::shared_ptr<RenderTarget> scene;
    FullScreen fill;
    MaterialHandle nothing;
    Meter meter;
    Reader reader;
    Frame frame;
};

/** The exposure a time after the light went from dim to bright, worked out by hand. **/
float fallen(const Meter::Follow& follow, float seconds) {
    return brightGoal + ((dimGoal - brightGoal) * std::exp(-follow.darken * seconds));
}

/** The exposure a time after it went from bright to dim. **/
float risen(const Meter::Follow& follow, float seconds) {
    return dimGoal + ((brightGoal - dimGoal) * std::exp(-follow.brighten * seconds));
}

BOOST_AUTO_TEST_SUITE(meter_test)

/**
 * The average is of the logarithm of every pixel's brightness, each counted once, for a scene
 * whose sides are not multiples of what a pass reduces by. Black, light below 0 and a channel that
 * is not a number count as a 1024th of white, and light with no limit as the largest half float.
 **/
BOOST_AUTO_TEST_CASE(the_exposure_is_worked_out_from_every_pixel) {
    v3d::test::Headless headless(byteFormat, 4, 1);
    const float odd = std::numeric_limits<float>::quiet_NaN();
    const float endless = std::numeric_limits<float>::infinity();
    const std::array<VkExtent2D, 5> sizes = { VkExtent2D{1, 1}, VkExtent2D{4, 4}, VkExtent2D{5, 3}, VkExtent2D{37, 21}, VkExtent2D{130, 66} };
    for (const VkExtent2D& size : sizes) {
        BOOST_TEST_CONTEXT(size.width << " by " << size.height) {
            std::vector<float> light;
            double total = 0.0;
            const uint32_t count = size.width * size.height;
            for (uint32_t texel = 0; texel < count; texel++) {
                // powers of two, which a half float holds exactly, uneven across the scene
                const float grey = std::exp2(static_cast<float>((texel * texel) % 13) - 5.0F);
                std::array<float, 3> colour = { grey, grey * 2.0F, grey * 0.5F };
                double brightness = grey * ((0.2126 * 1.0) + (0.7152 * 2.0) + (0.0722 * 0.5));
                if (texel % 11 == 5) {
                    colour = { 0.0F, -4.0F, odd };
                    brightness = 1.0 / 1024.0;
                } else if (texel % 17 == 9) {
                    colour = { endless, endless, endless };
                    brightness = 65504.0;
                }
                light.insert(light.end(), { colour[0], colour[1], colour[2], 1.0F });
                total += std::log2(brightness);
            }
            const FloatScene scene(&headless, light, size.width, size.height);
            Meter meter(headless.context->services(), scene.target(), "pattern");
            Reader reader(&headless, meter.exposure());
            Frame frame;
            scene.draw(&frame);
            meter.submit(&frame, {.elapsed = 0.0F, .lowest = -20.0F, .highest = 20.0F});
            const float goal = whiteGoal - static_cast<float>(total / count);
            BOOST_TEST(std::abs(reader.read(&frame) - goal) < tolerance);
        }
    }
    BOOST_TEST(headless.silent());
}

/**
 * A scene steps from dim to bright and back. The exposure moves along the curve worked out by hand,
 * at the falling rate and then at the rising one, and settles at the goal of each. A frame rate of
 * 30 and one of 120 are at the same exposure at the same time.
 **/
BOOST_AUTO_TEST_CASE(the_exposure_takes_the_same_time_at_any_frame_rate) {
    v3d::test::Headless headless(byteFormat, 4, 1);
    // the checks are half a second apart, and the last is after the exposure has settled
    const int checks = 8;
    std::array<std::vector<float>, 2> reached;
    const std::array<int, 2> rates = { 30, 120 };
    for (std::size_t run = 0; run < rates.size(); run++) {
        Followed followed(&headless);
        const Meter::Follow follow{.elapsed = 1.0F / static_cast<float>(rates[run]), .brighten = 2.5F, .darken = 4.0F};
        BOOST_TEST(std::abs(followed.draw(dim, follow) - dimGoal) < tolerance);
        for (const float light : { bright, dim }) {
            const bool falls = light == bright;
            for (int check = 1; check <= checks; check++) {
                float exposure = 0.0F;
                for (int frame = 0; frame < rates[run] / 2; frame++) {
                    exposure = followed.draw(light, follow);
                }
                const float seconds = static_cast<float>(check) * 0.5F;
                const float hand = falls ? fallen(follow, seconds) : risen(follow, seconds);
                BOOST_TEST(std::abs(exposure - hand) < tolerance);
                reached[run].push_back(exposure);
            }
            BOOST_TEST(std::abs(reached[run].back() - (falls ? brightGoal : dimGoal)) < tolerance);
        }
    }
    float most = 0.0F;
    for (std::size_t check = 0; check < reached[0].size(); check++) {
        most = std::max(most, std::abs(reached[0][check] - reached[1][check]));
    }
    BOOST_TEST_MESSAGE("30 and 120 frames a second are at most " << most << " stops apart");
    BOOST_TEST(most < tolerance);
    BOOST_TEST(headless.silent());
}

/**
 * With no time passing, the exposure is the very float it was, whatever the scene does. A cut
 * takes it to its goal at once, and so does a frame after one that did not follow the scene.
 **/
BOOST_AUTO_TEST_CASE(a_paused_exposure_holds_and_a_cut_one_starts_again) {
    v3d::test::Headless headless(byteFormat, 4, 1);
    Followed followed(&headless);
    const Meter::Follow step{.elapsed = 0.1F};
    const Meter::Follow paused{.elapsed = 0.0F};
    followed.draw(dim, step);
    const float moving = followed.draw(bright, step);
    BOOST_TEST(moving < dimGoal - 1.0F);
    BOOST_TEST(moving > brightGoal + 1.0F);
    for (int frame = 0; frame < 5; frame++) {
        BOOST_TEST(followed.draw(frame % 2 == 0 ? bright : dim, paused) == moving);
    }
    BOOST_TEST(std::abs(followed.draw(bright, {.elapsed = 0.0F, .cut = true}) - brightGoal) < tolerance);

    // a frame that is drawn with no meter in it
    followed.meter.remove(&followed.frame);
    followed.frame.remove("bits");
    headless.submitAndWait(headless.context->ring()->begin());
    BOOST_TEST(std::abs(followed.draw(dim, step) - dimGoal) < tolerance);
    BOOST_TEST(headless.silent());
}

/**
 * A frame that was built and never drawn, as when the window has no image to draw into, leaves
 * its time and its cut to the frame drawn in its place.
 **/
BOOST_AUTO_TEST_CASE(a_skipped_frame_leaves_its_time_and_its_cut_to_the_next) {
    v3d::test::Headless headless(byteFormat, 4, 1);
    Followed followed(&headless);
    const Meter::Follow step{.elapsed = 0.1F};
    const auto skip = [&followed, &headless](float light, const Meter::Follow& follow) {
        followed.build(light, follow);
        followed.frame.reset();
        headless.context->ring()->skip();
    };
    // the first frame of all starts at its goal, though it is never drawn
    skip(dim, step);
    BOOST_TEST(std::abs(followed.draw(dim, step) - dimGoal) < tolerance);
    skip(bright, step);
    skip(bright, step);
    BOOST_TEST(std::abs(followed.draw(bright, step) - fallen(step, 0.3F)) < tolerance);
    skip(bright, {.elapsed = 0.1F, .cut = true});
    BOOST_TEST(std::abs(followed.draw(bright, step) - brightGoal) < tolerance);
    BOOST_TEST(headless.silent());
}

/**
 * The offset is added to the exposure the scene asks for, and the limits hold the sum.
 **/
BOOST_AUTO_TEST_CASE(the_offset_moves_the_goal_and_the_limits_hold_it) {
    v3d::test::Headless headless(byteFormat, 4, 1);
    Followed followed(&headless);
    const Meter::Follow cut{.elapsed = 0.0F, .cut = true, .lowest = -4.0F, .highest = 3.0F};
    BOOST_TEST(std::abs(followed.draw(1.0F, cut) - whiteGoal) < tolerance);
    BOOST_TEST(std::abs(followed.draw(1.0F, cut, 1.5F) - (whiteGoal + 1.5F)) < tolerance);
    BOOST_TEST(followed.draw(1.0F, cut, -3.0F) == cut.lowest);
    BOOST_TEST(followed.draw(dim, cut, 1.0F) == cut.highest);
    BOOST_TEST(followed.draw(bright, cut) == cut.lowest);
    BOOST_TEST(headless.silent());
}

/**
 * A scene resized while its exposure moves does not disturb it: in every frame the exposure is that
 * of a scene that kept its size, but for the rounding of the average. The passes of the old size
 * go, whether the new one needs more or fewer.
 **/
BOOST_AUTO_TEST_CASE(a_resize_does_not_disturb_the_exposure) {
    v3d::test::Headless headless(byteFormat, 4, 1);
    const Meter::Follow step{.elapsed = 0.05F};
    std::vector<float> kept;
    std::vector<float> resized;
    {
        Followed followed(&headless);
        kept.push_back(followed.draw(dim, step));
        for (int frame = 0; frame < 8; frame++) {
            kept.push_back(followed.draw(bright, step));
        }
    }
    {
        Followed followed(&headless);
        resized.push_back(followed.draw(dim, step));
        // the scene, the exposure, the pass that reads it, and a pass for each width: 10, 3, 1
        BOOST_TEST(followed.frame.passes().size() == 3U + 3U);
        const std::array<VkExtent2D, 8> sizes = { VkExtent2D{40, 24}, VkExtent2D{300, 170}, VkExtent2D{300, 170}, VkExtent2D{3, 2},
            VkExtent2D{3, 2}, VkExtent2D{17, 90}, VkExtent2D{40, 24}, VkExtent2D{40, 24} };
        const std::array<std::size_t, 8> levels = { 3, 5, 5, 1, 1, 4, 3, 3 };
        for (std::size_t frame = 0; frame < sizes.size(); frame++) {
            const VkExtent2D size = sizes[frame];
            if (size.width != followed.scene->extent().width) {
                followed.scene->recreate(size.width, size.height);
                followed.meter.resize();
            }
            resized.push_back(followed.draw(bright, step));
            BOOST_TEST(followed.frame.passes().size() == 3U + levels[frame]);
        }
    }
    BOOST_TEST_REQUIRE(kept.size() == resized.size());
    for (std::size_t frame = 0; frame < kept.size(); frame++) {
        BOOST_TEST(std::abs(kept[frame] - resized[frame]) < 0.00001F);
    }
    BOOST_TEST(headless.silent());
}

/**
 * A time or a rate below 0, a number that is not finite, and limits the wrong way round are
 * refused, and nothing is added to the frame. A ring with one frame in flight is refused too.
 **/
BOOST_AUTO_TEST_CASE(what_no_exposure_can_follow_is_refused) {
    const v3d::test::Headless headless(byteFormat, 4, 1);
    const auto scene = boost::make_shared<RenderTarget>(*headless.context, RenderTarget::Spec{.width = 8, .height = 8, .colour = floatFormat});
    Meter meter(headless.context->services(), scene, "refused");
    const float odd = std::numeric_limits<float>::quiet_NaN();
    Frame frame;
    BOOST_CHECK_THROW(meter.submit(&frame, {.elapsed = -0.1F}), std::invalid_argument);
    BOOST_CHECK_THROW(meter.submit(&frame, {.elapsed = odd}), std::invalid_argument);
    BOOST_CHECK_THROW(meter.submit(&frame, {.elapsed = 0.1F, .brighten = -1.0F}), std::invalid_argument);
    BOOST_CHECK_THROW(meter.submit(&frame, {.elapsed = 0.1F, .darken = -1.0F}), std::invalid_argument);
    BOOST_CHECK_THROW(meter.submit(&frame, {.elapsed = 0.1F, .lowest = 1.0F, .highest = 0.0F}), std::invalid_argument);
    BOOST_CHECK_THROW(meter.submit(&frame, {.elapsed = 0.1F}, odd), std::invalid_argument);
    BOOST_TEST(frame.passes().empty());

    const v3d::render::realtime::DeviceContext single(headless.logger, headless.device, byteFormat, VkExtent2D{4, 1}, 1);
    const auto alone = boost::make_shared<RenderTarget>(single, RenderTarget::Spec{.width = 8, .height = 8, .colour = floatFormat});
    BOOST_CHECK_THROW(Meter(single.services(), alone, "single"), std::runtime_error);
    BOOST_TEST(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
