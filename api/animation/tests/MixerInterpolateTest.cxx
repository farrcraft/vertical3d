/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

using v3d::animation::Channel;
using v3d::animation::Clip;
using v3d::animation::Mixer;
using v3d::animation::Pose;

namespace {

constexpr uint32_t WALK = 0;
constexpr uint32_t RUN = 1;
constexpr uint32_t WAVE = 2;

/**
 * A mixer stepped in eighths of a second, which draws the joint at many moments of each step and
 * keeps the furthest it moved between two of them.
 **/
struct Drawn final {
    Mixer mixer{};
    std::optional<float> last{};
    float furthest = 0.0F;

    /**
     * Take a step in which one clip is started, or none.
     **/
    void step(const std::optional<Mixer::Start>& start = std::nullopt);
};

/**
 * A clip of a second that moves the one joint along x in a straight line.
 **/
Clip slide(const glm::vec2& ends) {
    Channel channel;
    channel.times = { 0.0F, 1.0F };
    channel.values = { glm::vec4(ends.x, 0.0F, 0.0F, 0.0F), glm::vec4(ends.y, 0.0F, 0.0F, 0.0F) };
    Clip clip;
    clip.duration = 1.0F;
    clip.channels = { channel };
    return clip;
}

/**
 * The walk moves the joint from 0 to 8, and the run and the wave hold it at 40 and 100.
 **/
std::vector<Clip> clips() {
    return { slide({ 0.0F, 8.0F }), slide({ 40.0F, 40.0F }), slide({ 100.0F, 100.0F }) };
}

Mixer::Start looped(uint32_t clip, float fade = 0.0F) {
    return { .clip = clip, .end = 1.0F, .loops = true, .fade = fade };
}

/**
 * Where a mixer puts the joint along x.
 **/
float at(const Mixer& mixer) {
    Pose pose;
    pose.joints.resize(1);
    v3d::animation::sample(mixer, clips(), &pose);
    return pose.joints[0].translation.x;
}

void Drawn::step(const std::optional<Mixer::Start>& start) {
    constexpr int MOMENTS = 64;
    const Mixer before = mixer;
    if (start) {
        mixer.play(0, *start);
    }
    mixer.step(0.125F);
    for (int moment = 0; moment <= MOMENTS; moment++) {
        const float now = at(v3d::animation::interpolate(before, mixer, static_cast<float>(moment) / static_cast<float>(MOMENTS)));
        furthest = std::max(furthest, std::abs(now - last.value_or(now)));
        last = now;
    }
}

BOOST_AUTO_TEST_SUITE(mixer_interpolate_test)

/**
 * The time and the weight of an entry are drawn part way between two steps.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_time_and_weight_between_steps_test) {
    Mixer before;
    before.play(0, looped(WALK));
    before.step(0.25F);
    Mixer after = before;
    after.weight(0, 0.5F);
    after.step(0.5F);

    const Mixer drawn = v3d::animation::interpolate(before, after, 0.5F);
    BOOST_REQUIRE_EQUAL(drawn.layers().size(), 1U);
    BOOST_REQUIRE_EQUAL(drawn.layers()[0].entries.size(), 1U);
    BOOST_CHECK_EQUAL(drawn.layers()[0].entries[0].time, 0.5F);
    BOOST_CHECK_EQUAL(drawn.layers()[0].entries[0].weight, 0.75F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.0F)), at(before));
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 1.0F)), at(after));
}

/**
 * Across the end of a loop the time is drawn forwards through the end, not back through the clip.
 * A step that passes two ends is drawn through both.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_forwards_through_a_loop_test) {
    Mixer before;
    before.play(0, looped(WALK));
    before.step(0.75F);
    Mixer after = before;
    after.step(0.5F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.25F)), 7.0F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.75F)), 1.0F);

    after.step(1.0F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.75F)), 7.0F);
}

/**
 * A clip that holds its end is drawn up to it, not past it.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_a_clip_up_to_its_end_test) {
    Mixer before;
    before.play(0, { .clip = WALK, .end = 1.0F });
    before.step(0.75F);
    Mixer after = before;
    after.step(0.5F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.5F)), 7.0F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 1.0F)), 8.0F);
}

/**
 * The step a fade starts in is drawn from the clip being faded from, and the new clip from its
 * begin.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_a_fade_from_its_start_test) {
    Mixer before;
    before.play(0, looped(RUN));
    before.step(0.25F);
    Mixer after = before;
    after.play(0, looped(WAVE, 1.0F));
    after.step(0.5F);

    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.0F)), 40.0F);
    const Mixer drawn = v3d::animation::interpolate(before, after, 0.5F);
    BOOST_CHECK_EQUAL(at(drawn), 55.0F);
    BOOST_CHECK_EQUAL(drawn.layers()[0].entries.back().time, 0.25F);
}

/**
 * The step a fade finishes in still draws the clip being faded from, though the mixer has let it
 * go.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_a_fade_to_its_end_test) {
    Mixer before;
    before.play(0, looped(RUN));
    before.play(0, looped(WAVE, 1.0F));
    before.step(0.5F);
    Mixer after = before;
    after.step(0.5F);
    BOOST_REQUIRE_EQUAL(after.layers()[0].entries.size(), 1U);

    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.5F)), 85.0F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 1.0F)), 100.0F);
}

/**
 * A change with no fade shows the new clip for the whole of the step.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_a_cut_at_once_test) {
    Mixer before;
    before.play(0, looped(RUN));
    before.step(0.25F);
    Mixer after = before;
    after.play(0, looped(WAVE));
    after.step(0.25F);
    BOOST_CHECK_EQUAL(at(v3d::animation::interpolate(before, after, 0.0F)), 100.0F);
}

/**
 * The pose moves without a jump through a fade, and through a chain of three clips whose fades
 * finish inside a step. The steepest change drawn here is under 2 between two moments.
 **/
BOOST_AUTO_TEST_CASE(mixer_draws_a_chain_without_a_jump_test) {
    Drawn drawn;
    drawn.step(looped(RUN));
    drawn.step(looped(WAVE, 0.4F));
    drawn.step(looped(WALK, 0.5F));
    drawn.step(looped(RUN, 0.3F));
    BOOST_CHECK_EQUAL(drawn.mixer.layers()[0].entries.size(), 4U);
    for (int step = 0; step < 4; step++) {
        drawn.step();
    }
    BOOST_CHECK_EQUAL(drawn.mixer.layers()[0].entries.size(), 1U);
    BOOST_CHECK_EQUAL(*drawn.last, 40.0F);
    BOOST_CHECK_LT(drawn.furthest, 2.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
