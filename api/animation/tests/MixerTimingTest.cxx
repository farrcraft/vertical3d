/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Mixer.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

using v3d::animation::Mixer;

namespace {

constexpr uint32_t WALK = 0;
constexpr uint32_t JUMP = 1;
constexpr uint32_t LAND = 2;

/**
 * A clip of a second that holds its last pose.
 **/
Mixer::Start once(uint32_t clip) {
    return { .clip = clip, .end = 1.0F };
}

Mixer::Start looped(uint32_t clip) {
    return { .clip = clip, .end = 1.0F, .loops = true };
}

/**
 * The entry a layer is playing.
 **/
const Mixer::Entry& playing(const Mixer& mixer, std::size_t layer = 0) {
    return mixer.layers()[layer].entries.back();
}

/**
 * The last step's notices, each as its kind's first letter, its layer and its clip.
 **/
std::string told(const Mixer& mixer) {
    std::string text;
    for (const Mixer::Notice& notice : mixer.notices()) {
        if (!text.empty()) {
            text += ' ';
        }
        switch (notice.kind) {
            case Mixer::Notice::Kind::Started:
                text += 'S';
                break;
            case Mixer::Notice::Kind::Interrupted:
                text += 'I';
                break;
            case Mixer::Notice::Kind::Ended:
                text += 'E';
                break;
            case Mixer::Notice::Kind::Completed:
                text += 'C';
                break;
            case Mixer::Notice::Kind::Fired:
                text += 'F';
                break;
            case Mixer::Notice::Kind::Reset:
                text += 'R';
                break;
        }
        text += std::to_string(notice.layer);
        text += notice.clip == Mixer::none ? "-" : std::to_string(notice.clip);
    }
    return text;
}

BOOST_AUTO_TEST_SUITE(mixer_timing_test)

/**
 * A time scale of two reaches the clip's end in half the time, and a speed below 0 stands still.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_speed_scales_the_time_test) {
    Mixer mixer;
    Mixer::Start jump = once(JUMP);
    jump.speed = 2.0F;
    mixer.play(0, jump);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.5F);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).time, 1.0F);
    BOOST_CHECK_EQUAL(told(mixer), "C01");

    // a clip that holds its last pose reached its end once
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).time, 1.0F);
    BOOST_CHECK_EQUAL(told(mixer), "");

    mixer.play(0, looped(WALK));
    mixer.speed(0, -1.0F);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.0F);
}

/**
 * An entry plays the part of its clip between its start and its end.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_entry_plays_part_of_a_clip_test) {
    Mixer mixer;
    mixer.play(0, { .clip = WALK, .begin = 0.25F, .end = 0.75F, .loops = true });
    mixer.step(0.625F);
    BOOST_CHECK_EQUAL(playing(mixer).begin, 0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.125F);
    BOOST_CHECK_EQUAL(playing(mixer).completed, 1U);
}

/**
 * Playing the clip a layer is playing changes nothing, and restart starts it again.
 **/
BOOST_AUTO_TEST_CASE(mixer_playing_the_same_clip_again_test) {
    Mixer mixer;
    const uint32_t first = mixer.play(0, looped(WALK));
    mixer.queue(0, once(JUMP));
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(mixer.play(0, looped(WALK)), first);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.5F);
    BOOST_CHECK_EQUAL(mixer.layers()[0].queued.size(), 1U);

    Mixer::Start again = looped(WALK);
    again.restart = true;
    BOOST_CHECK_NE(mixer.play(0, again), first);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.0F);
    BOOST_CHECK(mixer.layers()[0].queued.empty());
}

/**
 * A queued clip starts at the moment the one before reaches its end, and plays the rest of the
 * step. The one behind it waits for its end in turn.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_queued_clip_starts_at_the_end_of_the_one_before_test) {
    Mixer mixer;
    mixer.play(0, once(JUMP));
    const uint32_t land = mixer.queue(0, once(LAND));
    mixer.queue(0, looped(WALK));
    mixer.step(0.75F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, JUMP);
    mixer.step(0.75F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, LAND);
    BOOST_CHECK_EQUAL(playing(mixer).id, land);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.5F);
    BOOST_CHECK_EQUAL(told(mixer), "C01 I01 S02 E01");
    BOOST_CHECK_EQUAL(mixer.notices()[2].at, 0.25F);
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, WALK);
}

/**
 * A queued clip's delay counts from the end of the clip before, which holds its last pose until
 * then.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_queued_clip_waits_its_delay_test) {
    Mixer mixer;
    mixer.play(0, once(JUMP));
    mixer.queue(0, once(LAND), 0.5F);
    mixer.step(1.25F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, JUMP);
    mixer.step(0.125F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, JUMP);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, LAND);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.125F);
}

/**
 * A clip queued behind a looping one starts at the end of the loop it is on. One queued on a layer
 * that plays nothing starts after its delay.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_clip_queued_behind_a_loop_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    mixer.step(1.5F);
    mixer.queue(0, once(JUMP));
    mixer.queue(1, once(LAND), 0.25F);
    mixer.step(0.375F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, WALK);
    BOOST_CHECK_EQUAL(playing(mixer, 1).clip, LAND);
    BOOST_CHECK_EQUAL(playing(mixer, 1).time, 0.125F);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(playing(mixer).clip, JUMP);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.125F);
}

/**
 * A step gives one result however it is divided.
 **/
BOOST_AUTO_TEST_CASE(mixer_one_long_step_is_many_short_ones_test) {
    Mixer whole;
    whole.play(0, once(JUMP));
    Mixer::Start land = once(LAND);
    land.fade = 0.5F;
    whole.queue(0, land, 0.25F);
    whole.queue(0, looped(WALK));
    Mixer parts = whole;

    whole.step(3.0F);
    for (std::size_t part = 0; part < 48; part++) {
        parts.step(0.0625F);
    }
    BOOST_CHECK_EQUAL(playing(whole).clip, WALK);
    BOOST_CHECK_EQUAL(playing(whole).time, 0.75F);
    BOOST_CHECK_EQUAL(playing(parts).clip, WALK);
    BOOST_CHECK_EQUAL(playing(parts).time, 0.75F);
    BOOST_CHECK_EQUAL(told(whole), "S01 C01 I01 S02 E01 C02 I02 S00 E02");
}

/**
 * A step lists what happened in the order it happened, what play() did first, and two layers at
 * one time by layer. The next step replaces the list.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_step_lists_its_notices_in_order_test) {
    Mixer mixer;
    mixer.play(1, looped(WALK));
    mixer.play(0, looped(WALK));
    BOOST_CHECK(mixer.notices().empty());
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(told(mixer), "S00 S10");

    Mixer::Start jump = once(JUMP);
    jump.fade = 0.75F;
    mixer.play(0, jump);
    mixer.step(1.5F);
    // the walk loops at 0.5 on both layers, its fade out ends at 0.75, and the jump ends at 1
    BOOST_CHECK_EQUAL(told(mixer), "I00 S01 C00 C10 E00 C01 C10");
    BOOST_CHECK_EQUAL(mixer.notices()[4].at, 0.75F);

    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(told(mixer), "");
}

/**
 * A clip ends at the moment any clip above it has faded in, though a newer one is still fading.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_covered_clip_ends_during_a_newer_fade_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    Mixer::Start jump = once(JUMP);
    jump.fade = 0.5F;
    mixer.play(0, jump);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(told(mixer), "S00 I00 S01");

    Mixer::Start land = once(LAND);
    land.fade = 1.0F;
    mixer.play(0, land);
    mixer.step(0.5F);
    BOOST_REQUIRE_EQUAL(told(mixer), "I01 S02 E00");
    BOOST_CHECK_EQUAL(mixer.notices()[2].at, 0.25F);
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries.size(), 2U);

    // the walk has left, so it lists no loop, and the jump ends once
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(told(mixer), "C01 C02 E01");
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries.size(), 1U);
}

/**
 * Of two fades that finish together, the higher covers every clip before it.
 **/
BOOST_AUTO_TEST_CASE(mixer_two_fades_that_finish_together_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    Mixer::Start jump = once(JUMP);
    jump.fade = 0.5F;
    mixer.play(0, jump);
    mixer.step(0.25F);
    Mixer::Start land = once(LAND);
    land.fade = 0.25F;
    mixer.play(0, land);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(told(mixer), "I01 S02 E00 E01");
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries.size(), 1U);
}

/**
 * A layer given a new clip before each fade finishes holds only the fades still running.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_layer_interrupted_again_and_again_stays_short_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    for (uint32_t turn = 0; turn < 64; turn++) {
        Mixer::Start next = looped(turn % 2 == 0 ? JUMP : WALK);
        next.fade = 0.25F;
        mixer.play(0, next);
        mixer.step(0.125F);
        BOOST_CHECK_EQUAL(mixer.layers()[0].entries.size(), 2U);
    }
}

/**
 * A step that passes a clip's end twice lists two loops, each at its own time.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_step_lists_every_loop_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    mixer.step(2.5F);
    BOOST_CHECK_EQUAL(told(mixer), "S00 C00 C00");
    BOOST_CHECK_EQUAL(mixer.notices()[1].at, 1.0F);
    BOOST_CHECK_EQUAL(mixer.notices()[2].at, 2.0F);
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.5F);
}

/**
 * A clip of one pose reaches its end once, on its first step, and an empty entry never does.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_still_pose_ends_once_test) {
    Mixer mixer;
    mixer.play(0, { .clip = WALK, .loops = true });
    mixer.play(1, {});
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(told(mixer), "S00 C00 S1-");
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(told(mixer), "");
}

/**
 * A step that is not a time above 0 moves nothing, and still lists what play() did.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_step_of_no_length_moves_nothing_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    mixer.step(std::numeric_limits<float>::quiet_NaN());
    BOOST_CHECK_EQUAL(told(mixer), "S00");
    mixer.step(-1.0F);
    BOOST_CHECK_EQUAL(told(mixer), "");
    BOOST_CHECK_EQUAL(playing(mixer).time, 0.0F);
}

/**
 * A step that would pass the end of a loop millions of times returns, with a bounded list.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_step_passes_a_bounded_number_of_loops_test) {
    Mixer mixer;
    Mixer::Start walk = looped(WALK);
    walk.speed = 1e30F;
    mixer.play(0, walk);
    mixer.step(1.0F);
    BOOST_CHECK_LE(mixer.notices().size(), 2000U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
