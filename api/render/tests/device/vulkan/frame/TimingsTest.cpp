/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/frame/Recorder.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/frame/Timings.h>
#include <api/render/tests/device/support/Headless.h>

#include <cmath>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

using v3d::render::realtime::frame::Frame;
using v3d::render::realtime::frame::Pass;
using v3d::render::realtime::frame::Recorder;
using v3d::render::realtime::frame::RenderTarget;
using v3d::render::realtime::vulkan::frame::Timings;

namespace {

const VkFormat colourFormat = VK_FORMAT_R8G8B8A8_UNORM;
const uint32_t width = 64;
const uint32_t height = 32;

BOOST_AUTO_TEST_SUITE(timings_test)

/**
 * Two passes are timed under their names, in the order they were recorded, and every span is a
 * real duration. The times are read when the ring slot that recorded them is begun again.
 **/
BOOST_AUTO_TEST_CASE(each_pass_is_timed_under_its_name) {
    v3d::test::Headless headless(colourFormat, width, height);
    Timings& timings = headless.context->ring()->timings();
    if (!timings.enabled()) {
        BOOST_TEST_MESSAGE("the graphics queue writes no timestamps, so there is nothing to time");
        return;
    }

    const boost::shared_ptr<RenderTarget> target =
        boost::make_shared<RenderTarget>(*headless.context,
            RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat});
    Recorder::Target described;
    described.image = target->image();
    described.view = target->view();
    described.extent = target->extent();
    described.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    Frame frame;
    frame.pass("first")->clearColour(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
    const boost::shared_ptr<Pass> second = frame.pass("second");
    second->keepColour();

    BOOST_CHECK(timings.last().empty());
    // a slot's spans are read when the slot is begun again, so record one full round of the
    // ring and one frame more
    const uint32_t frames = headless.context->ring()->framesInFlight() + 1;
    for (uint32_t index = 0; index < frames; ++index) {
        VkCommandBuffer commands = headless.context->ring()->begin();
        Recorder::record(commands, frame, described, *headless.context->resources(),
            headless.context->frameUniforms().get(), &timings);
        headless.submitAndWait(commands);
    }

    const std::vector<Timings::Timing>& spans = timings.last();
    BOOST_REQUIRE_EQUAL(spans.size(), 2U);
    BOOST_CHECK_EQUAL(spans[0].name, "first");
    BOOST_CHECK_EQUAL(spans[1].name, "second");
    for (const Timings::Timing& span : spans) {
        BOOST_CHECK(std::isfinite(span.milliseconds));
        BOOST_CHECK(span.milliseconds >= 0.0);
        // the pass only clears a 64 by 32 target, so a span near a second is a misread
        BOOST_CHECK(span.milliseconds < 1000.0);
    }
    BOOST_CHECK(headless.silent());
}

/**
 * A frame recorded with no timings records no timestamp queries, and the ring's timings read
 * nothing from it.
 **/
BOOST_AUTO_TEST_CASE(a_frame_recorded_without_timings_times_nothing) {
    v3d::test::Headless headless(colourFormat, width, height);
    const boost::shared_ptr<RenderTarget> target =
        boost::make_shared<RenderTarget>(*headless.context,
            RenderTarget::Spec{.width = width, .height = height, .colour = colourFormat});
    Recorder::Target described;
    described.image = target->image();
    described.view = target->view();
    described.extent = target->extent();
    described.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    Frame frame;
    frame.pass("colour");
    for (uint32_t index = 0; index < headless.context->ring()->framesInFlight() + 1; ++index) {
        VkCommandBuffer commands = headless.context->ring()->begin();
        Recorder::record(commands, frame, described, *headless.context->resources(), headless.context->frameUniforms().get());
        headless.submitAndWait(commands);
    }
    BOOST_CHECK(headless.context->ring()->timings().last().empty());
    BOOST_CHECK(headless.silent());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
