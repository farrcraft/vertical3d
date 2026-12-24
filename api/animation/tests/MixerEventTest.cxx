/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Clip.h>
#include <api/animation/Curve.h>
#include <api/animation/Mixer.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

using v3d::animation::Clip;
using v3d::animation::Curve;
using v3d::animation::Mixer;

namespace {

constexpr uint32_t WALK = 0;
constexpr uint32_t JUMP = 1;

/**
 * A clip of a second with an event key at each time. Each key names the event of its own index.
 **/
Clip keyed(std::initializer_list<float> times) {
    Clip clip;
    clip.duration = 1.0F;
    for (const float time : times) {
        clip.events.push_back({ .time = time, .event = static_cast<uint32_t>(clip.events.size()) });
    }
    return clip;
}

Mixer::Start once(uint32_t clip) {
    return { .clip = clip, .end = 1.0F };
}

Mixer::Start looped(uint32_t clip) {
    return { .clip = clip, .end = 1.0F, .loops = true };
}

/**
 * The events the last step reported, each as its layer, its clip and its key.
 **/
std::string fired(const Mixer& mixer) {
    std::string text;
    for (const Mixer::Notice& notice : mixer.notices()) {
        if (notice.kind == Mixer::Notice::Kind::Fired) {
            text += text.empty() ? "" : " ";
            text += std::to_string(notice.layer) + std::to_string(notice.clip) + std::to_string(notice.key);
        }
    }
    return text;
}

BOOST_AUTO_TEST_SUITE(mixer_event_test)

/**
 * A step lists the keys it passed on every layer by time, and two at one time by layer.
 **/
BOOST_AUTO_TEST_CASE(mixer_events_are_listed_by_time_and_then_by_layer_test) {
    const std::vector<Clip> clips = { keyed({ 0.25F, 0.75F }), keyed({ 0.125F, 0.75F }) };
    Mixer mixer;
    const uint32_t jump = mixer.play(1, once(JUMP));
    mixer.play(0, once(WALK));
    mixer.step(0.875F, clips);
    BOOST_REQUIRE_EQUAL(fired(mixer), "110 000 001 111");

    const Mixer::Notice& last = mixer.notices().back();
    BOOST_CHECK_EQUAL(last.at, 0.75F);
    BOOST_CHECK_EQUAL(last.entry, jump);
    BOOST_CHECK_EQUAL(last.event, 1U);
}

/**
 * A key is reported once however the steps fall: by the step that ends on it, not by the next.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_event_is_reported_once_test) {
    const std::vector<Clip> clips = { keyed({ 0.0F, 0.5F, 1.0F }) };
    Mixer mixer;
    mixer.play(0, once(WALK));
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "000 001");
    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "");
    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "002");
    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "");
}

/**
 * A looping clip reports a key on every loop, twice for a step that passes two loops, and at the
 * moment the clip's speed brings it there.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_looping_clip_reports_its_events_each_loop_test) {
    const std::vector<Clip> clips = { keyed({ 0.5F }) };
    Mixer mixer;
    Mixer::Start walk = looped(WALK);
    walk.speed = 2.0F;
    mixer.play(0, walk);
    mixer.step(1.0F, clips);
    BOOST_REQUIRE_EQUAL(fired(mixer), "000 000");
    BOOST_CHECK_EQUAL(mixer.notices()[1].at, 0.25F);
    BOOST_CHECK_EQUAL(mixer.notices()[3].at, 0.75F);
    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "000");
}

/**
 * Where a loop begins again, the key at its end comes first, then the loop, then the key at its
 * begin. Neither is reported again by the next step.
 **/
BOOST_AUTO_TEST_CASE(mixer_events_at_both_ends_of_a_loop_test) {
    const std::vector<Clip> clips = { keyed({ 0.0F, 1.0F }) };
    Mixer mixer;
    mixer.play(0, looped(WALK));
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "000");
    mixer.step(0.5F, clips);
    BOOST_REQUIRE_EQUAL(mixer.notices().size(), 3U);
    BOOST_CHECK_EQUAL(mixer.notices()[0].key, 1U);
    BOOST_CHECK(mixer.notices()[1].kind == Mixer::Notice::Kind::Completed);
    BOOST_CHECK_EQUAL(mixer.notices()[2].key, 0U);
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "");
}

/**
 * An entry reports only the keys in the part of its clip that plays, both ends included.
 **/
BOOST_AUTO_TEST_CASE(mixer_events_outside_the_part_that_plays_test) {
    const std::vector<Clip> clips = { keyed({ 0.0F, 0.25F, 0.5F, 0.75F, 1.0F }) };
    Mixer mixer;
    mixer.play(0, { .clip = WALK, .begin = 0.25F, .end = 0.75F });
    mixer.step(2.0F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "001 002 003");

    // a still pose passes the keys where it stands, once
    mixer.play(1, { .clip = WALK, .begin = 0.5F, .end = 0.5F, .loops = true });
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "102");
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "");
}

/**
 * An entry fading in reports its first key at once, and the one fading out reports nothing.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_fade_reports_the_incoming_clips_events_test) {
    const std::vector<Clip> clips = { keyed({ 0.25F, 0.5F }), keyed({ 0.0F, 0.25F }) };
    Mixer mixer;
    mixer.play(0, looped(WALK));
    mixer.step(0.125F, clips);
    Mixer::Start jump = once(JUMP);
    jump.fade = 1.0F;
    mixer.play(0, jump);
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "010 011");
}

/**
 * An entry fading out reports a key while the fade is below its threshold, at the key's own moment
 * in the step. One of 1 reports until the entry ends.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_outgoing_clip_reports_below_its_threshold_test) {
    const std::vector<Clip> clips = { keyed({ 0.25F, 0.5F, 0.75F }), keyed({}) };
    Mixer::Start walk = looped(WALK);
    walk.eventThreshold = 0.5F;
    Mixer::Start jump = once(JUMP);
    jump.fade = 1.0F;
    Mixer half;
    half.play(0, walk);
    half.play(0, jump);
    half.step(1.0F, clips);
    BOOST_CHECK_EQUAL(fired(half), "000");

    walk.eventThreshold = 1.0F;
    jump.fade = 0.75F;
    Mixer full;
    full.play(0, walk);
    full.play(0, jump);
    full.step(1.0F, clips);
    BOOST_CHECK_EQUAL(fired(full), "000 001");
}

/**
 * The threshold is of the eased fade, so a fade that starts slowly reports for longer.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_event_threshold_reads_the_eased_fade_test) {
    const std::vector<Clip> clips = { keyed({ 0.25F, 0.5F, 0.875F }), keyed({}) };
    const std::vector<Curve::Key> late = {
        { .frame = 0.0F, .value = 0.0F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 0.75F, .value = 0.0F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 1.0F, .value = 1.0F, .interpolation = Curve::Interpolation::Linear }
    };
    Mixer mixer;
    Mixer::Start walk = looped(WALK);
    walk.eventThreshold = 0.25F;
    mixer.play(0, walk);
    Mixer::Start jump = once(JUMP);
    jump.fade = 1.0F;
    jump.easing = boost::make_shared<Curve>(late);
    mixer.play(0, jump);
    mixer.step(1.0F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "000 001");
}

/**
 * In a chain only the newest clip reports by default. An older one is measured by the fade above it
 * that has gone furthest.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_chain_reports_by_the_furthest_fade_test) {
    const std::vector<Clip> clips = { keyed({ 0.125F, 0.375F }), keyed({ 0.125F }), keyed({ 0.125F }) };
    Mixer mixer;
    Mixer::Start walk = looped(WALK);
    walk.eventThreshold = 0.5F;
    mixer.play(0, walk);
    mixer.step(0.0625F, clips);
    Mixer::Start jump = once(JUMP);
    jump.fade = 8.0F;
    mixer.play(0, jump);
    mixer.step(0.0625F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "000");

    // the jump's fade has barely begun, and the land's passes one half before the walk's next key
    Mixer::Start land = once(2);
    land.fade = 0.375F;
    mixer.play(0, land);
    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries.size(), 3U);
    BOOST_CHECK_EQUAL(fired(mixer), "020");
}

/**
 * A queued clip's first key is reported as it starts. The loop it replaces reports the key at its
 * end, and not the one at its begin that the next loop would have.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_queued_clip_takes_over_the_events_test) {
    const std::vector<Clip> clips = { keyed({ 0.0F, 1.0F }), keyed({ 0.0F, 0.25F }) };
    for (const float fade : { 0.0F, 0.5F }) {
        Mixer mixer;
        mixer.play(0, looped(WALK));
        Mixer::Start jump = once(JUMP);
        jump.fade = fade;
        mixer.queue(0, jump);
        mixer.step(1.5F, clips);
        BOOST_CHECK_EQUAL(fired(mixer), "000 001 010 011");
    }
}

/**
 * A layer at no weight still reports, and an entry with no clip of the list reports nothing.
 **/
BOOST_AUTO_TEST_CASE(mixer_events_do_not_depend_on_weight_test) {
    const std::vector<Clip> clips = { keyed({ 0.5F }) };
    Mixer mixer;
    Mixer::Start walk = once(WALK);
    walk.weight = 0.0F;
    mixer.play(0, walk);
    mixer.play(1, once(JUMP));
    mixer.play(2, {});
    mixer.step(0.75F, clips);
    BOOST_CHECK_EQUAL(fired(mixer), "000");
}

/**
 * A step reports the same events however it is divided.
 **/
BOOST_AUTO_TEST_CASE(mixer_events_of_one_long_step_are_those_of_short_ones_test) {
    const std::vector<Clip> clips = { keyed({ 0.0F, 0.3F, 0.7F }), keyed({ 0.0F, 0.1F, 1.0F }) };
    Mixer whole;
    Mixer::Start walk = looped(WALK);
    walk.eventThreshold = 0.5F;
    whole.play(0, walk);
    Mixer::Start jump = looped(JUMP);
    jump.fade = 0.75F;
    whole.queue(0, jump, 0.5F);
    Mixer parts = whole;

    whole.step(4.0F, clips);
    std::string pieces;
    for (std::size_t part = 0; part < 64; part++) {
        parts.step(0.0625F, clips);
        const std::string piece = fired(parts);
        pieces += (pieces.empty() || piece.empty() ? "" : " ") + piece;
    }
    BOOST_CHECK_EQUAL(fired(whole), pieces);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
