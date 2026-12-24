/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Curve.h>
#include <api/animation/Fades.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

using v3d::animation::Channel;
using v3d::animation::Clip;
using v3d::animation::Curve;
using v3d::animation::Fades;
using v3d::animation::Mixer;
using v3d::animation::Pose;

namespace {

// the joints of the figure, and the clips it plays
constexpr uint16_t LEG = 0;
constexpr uint16_t ARM = 1;
constexpr uint16_t CHEST = 2;
constexpr uint32_t WALK = 0;
constexpr uint32_t WAVE = 1;
constexpr uint32_t BREATH = 2;
constexpr uint32_t RUN = 3;

/**
 * A channel that moves a joint along x from one end to the other in a straight line over a second.
 **/
Channel slide(uint16_t joint, const glm::vec2& ends) {
    Channel channel;
    channel.joint = joint;
    channel.times = { 0.0F, 1.0F };
    channel.values = { glm::vec4(ends.x, 0.0F, 0.0F, 0.0F), glm::vec4(ends.y, 0.0F, 0.0F, 0.0F) };
    return channel;
}

/**
 * Clips of a second each. The walk and the wave move every joint, the breath moves the chest by 1
 * from where it holds it, and the run holds every joint still.
 **/
std::vector<Clip> clips() {
    return {
        Clip{ "walk", 1.0F, { slide(LEG, { 0.0F, 8.0F }), slide(ARM, { 0.0F, 8.0F }), slide(CHEST, { 0.0F, 8.0F }) } },
        Clip{ "wave", 1.0F, { slide(LEG, { 100.0F, 100.0F }), slide(ARM, { 100.0F, 100.0F }), slide(CHEST, { 100.0F, 100.0F }) } },
        Clip{ "breath", 1.0F, { slide(CHEST, { 50.0F, 51.0F }) } },
        Clip{ "run", 1.0F, { slide(LEG, { 40.0F, 40.0F }), slide(ARM, { 40.0F, 40.0F }), slide(CHEST, { 40.0F, 40.0F }) } },
    };
}

/**
 * Where each joint rests.
 **/
Pose rested() {
    Pose pose;
    pose.joints.resize(3);
    for (Pose::Joint& joint : pose.joints) {
        joint.translation.x = -4.0F;
    }
    return pose;
}

/**
 * Where a mixer puts one joint along x.
 **/
float at(const Mixer& mixer, std::size_t joint) {
    Pose pose = rested();
    v3d::animation::sample(mixer, clips(), &pose);
    return pose.joints[joint].translation.x;
}

/**
 * A whole clip, looping.
 **/
Mixer::Start looped(uint32_t clip) {
    return { .clip = clip, .end = 1.0F, .loops = true };
}

/**
 * An entry with a fade of its own.
 **/
Mixer::Start faded(const Mixer::Start& start, float fade) {
    Mixer::Start slow = start;
    slow.fade = fade;
    return slow;
}

BOOST_AUTO_TEST_SUITE(mixer_test)

/**
 * A mixer that plays nothing leaves the pose it is given.
 **/
BOOST_AUTO_TEST_CASE(mixer_with_nothing_playing_leaves_the_pose_test) {
    Mixer mixer;
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(at(mixer, LEG), -4.0F);
    BOOST_CHECK(mixer.notices().empty());
}

/**
 * A wave masked to the arm over a walk gives the walk's legs and the wave's arm.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_masked_layer_moves_only_its_joints_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    Mixer::Start wave = looped(WAVE);
    wave.mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 0.0F, 1.0F });
    mixer.play(1, wave);
    mixer.step(0.5F);

    BOOST_CHECK_EQUAL(at(mixer, LEG), 4.0F);
    BOOST_CHECK_EQUAL(at(mixer, ARM), 100.0F);
    BOOST_CHECK_EQUAL(at(mixer, CHEST), 4.0F);
}

/**
 * A layer whose clip does not key a joint shows the layer below through it, with no mask.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_joint_the_clip_does_not_key_shows_the_layer_below_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    mixer.play(1, looped(BREATH));
    mixer.step(0.5F);

    BOOST_CHECK_EQUAL(at(mixer, LEG), 4.0F);
    BOOST_CHECK_CLOSE(at(mixer, CHEST), 50.5F, 1e-3F);
}

/**
 * An additive breath adds its change from its first pose to the chest, over a walk and a masked
 * wave, and moves nothing else.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_additive_layer_moves_on_top_test) {
    Mixer mixer;
    mixer.play(0, looped(WALK));
    Mixer::Start wave = looped(WAVE);
    wave.mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 0.0F, 1.0F });
    mixer.play(1, wave);
    Mixer::Start breath = looped(BREATH);
    breath.adds = true;
    mixer.play(2, breath);
    mixer.step(0.5F);

    BOOST_CHECK_EQUAL(at(mixer, LEG), 4.0F);
    BOOST_CHECK_EQUAL(at(mixer, ARM), 100.0F);
    BOOST_CHECK_CLOSE(at(mixer, CHEST), 4.5F, 1e-3F);

    mixer.weight(2, 0.5F);
    BOOST_CHECK_CLOSE(at(mixer, CHEST), 4.25F, 1e-3F);
}

/**
 * A layer's weight mixes its clip with the layers below, and one that is not a number is 0.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_weight_mixes_with_the_layers_below_test) {
    Mixer mixer;
    mixer.play(0, looped(RUN));
    Mixer::Start wave = looped(WAVE);
    wave.weight = 0.5F;
    mixer.play(1, wave);
    BOOST_CHECK_CLOSE(at(mixer, LEG), 70.0F, 1e-3F);

    mixer.weight(1, std::numeric_limits<float>::quiet_NaN());
    BOOST_CHECK_EQUAL(at(mixer, LEG), 40.0F);
    // a layer that plays nothing has no weight to change
    mixer.weight(7, 1.0F);
    BOOST_CHECK_EQUAL(mixer.layers().size(), 2U);
}

/**
 * A change of clip fades over its pair's time, else over the default, and an entry's own time
 * overrides both.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_fade_takes_its_time_from_the_entry_the_pair_or_the_default_test) {
    const auto fades = boost::make_shared<Fades>(1.0F);
    fades->set({ .from = WAVE, .to = RUN }, 0.5F);

    Mixer paired(fades);
    paired.play(0, looped(WAVE));
    paired.play(0, looped(RUN));
    BOOST_CHECK_EQUAL(at(paired, LEG), 100.0F);
    paired.step(0.25F);
    BOOST_CHECK_CLOSE(at(paired, LEG), 70.0F, 1e-3F);
    paired.step(0.25F);
    BOOST_CHECK_EQUAL(at(paired, LEG), 40.0F);

    // the pair is ordered, so the change back takes the default
    paired.play(0, looped(WAVE));
    paired.step(0.25F);
    BOOST_CHECK_CLOSE(at(paired, LEG), 55.0F, 1e-3F);

    Mixer own(fades);
    own.play(0, looped(WAVE));
    own.play(0, faded(looped(RUN), 0.25F));
    own.step(0.125F);
    BOOST_CHECK_CLOSE(at(own, LEG), 70.0F, 1e-3F);

    Mixer cut(fades);
    cut.play(0, looped(WAVE));
    cut.play(0, faded(looped(RUN), 0.0F));
    BOOST_CHECK_EQUAL(at(cut, LEG), 40.0F);
}

/**
 * A pair's or a default's time that is negative or not finite is a cut.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_fade_with_no_length_is_a_cut_test) {
    Fades fades(std::numeric_limits<float>::infinity());
    BOOST_CHECK_EQUAL(fades.between({ .from = WALK, .to = RUN }), 0.0F);
    fades.set({ .from = WALK, .to = RUN }, -1.0F);
    BOOST_CHECK_EQUAL(fades.between({ .from = WALK, .to = RUN }), 0.0F);
    BOOST_CHECK_EQUAL(Fades().between({ .from = WALK, .to = RUN }), 0.0F);
}

/**
 * An eased fade reaches half its weight where its curve does. An entry's curve overrides the one
 * its mixer's fades give.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_eased_fade_follows_its_curve_test) {
    const std::vector<Curve::Key> late = {
        { .frame = 0.0F, .value = 0.0F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 0.75F, .value = 0.5F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 1.0F, .value = 1.0F, .interpolation = Curve::Interpolation::Linear },
    };
    const std::vector<Curve::Key> early = {
        { .frame = 0.0F, .value = 0.0F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 0.25F, .value = 0.5F, .interpolation = Curve::Interpolation::Linear },
        { .frame = 1.0F, .value = 1.0F, .interpolation = Curve::Interpolation::Linear },
    };
    const auto fades = boost::make_shared<const Fades>(1.0F, boost::make_shared<const Curve>(late));

    Mixer mixer(fades);
    mixer.play(0, looped(WAVE));
    mixer.play(0, looped(RUN));
    mixer.step(0.75F);
    BOOST_CHECK_CLOSE(at(mixer, LEG), 70.0F, 1e-3F);

    Mixer own(fades);
    own.play(0, looped(WAVE));
    Mixer::Start run = looped(RUN);
    run.easing = boost::make_shared<const Curve>(early);
    own.play(0, run);
    own.step(0.25F);
    BOOST_CHECK_CLOSE(at(own, LEG), 70.0F, 1e-3F);
}

/**
 * A fade to an empty entry ends at the rest pose on the lowest layer, and at the layer below on a
 * higher one. A clip fades in from an empty entry.
 **/
BOOST_AUTO_TEST_CASE(mixer_an_empty_entry_fades_to_and_from_what_is_below_test) {
    Mixer mixer;
    mixer.play(0, looped(RUN));
    mixer.play(1, looped(WAVE));
    mixer.step(0.25F);

    mixer.play(1, faded(looped(Mixer::none), 0.5F));
    mixer.step(0.25F);
    BOOST_CHECK_CLOSE(at(mixer, LEG), 70.0F, 1e-3F);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(at(mixer, LEG), 40.0F);

    mixer.play(0, faded(looped(Mixer::none), 0.5F));
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(at(mixer, LEG), -4.0F);

    mixer.play(1, faded(looped(WAVE), 0.5F));
    BOOST_CHECK_EQUAL(at(mixer, LEG), -4.0F);
    mixer.step(0.25F);
    BOOST_CHECK_CLOSE(at(mixer, LEG), 48.0F, 1e-3F);
}

/**
 * Starting a clip during a fade leaves the pose where it was, and every clip of the chain plays
 * on until one above it has faded in. A clip that leaves does not move the pose.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_clip_started_during_a_fade_joins_the_chain_test) {
    Mixer mixer;
    mixer.play(0, looped(WAVE));
    mixer.step(0.25F);
    mixer.play(0, faded(looped(RUN), 0.5F));
    mixer.step(0.25F);
    const float before = at(mixer, LEG);
    BOOST_CHECK_CLOSE(before, 70.0F, 1e-3F);

    mixer.play(0, faded(looped(WALK), 0.5F));
    BOOST_CHECK_EQUAL(at(mixer, LEG), before);
    mixer.step(0.0009765625F);
    BOOST_CHECK_SMALL(at(mixer, LEG) - before, 0.5F);

    mixer.step(0.125F);
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries.size(), 3U);

    // the run has faded in and covers the wave, while the walk still fades in over the run
    mixer.step(0.25F);
    BOOST_REQUIRE_EQUAL(mixer.layers()[0].entries.size(), 2U);
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries[0].clip, RUN);
    BOOST_CHECK_CLOSE(at(mixer, LEG), 40.0F + (((0.3759765625F * 8.0F) - 40.0F) * 0.751953125F), 1e-3F);

    mixer.step(0.125F);
    BOOST_REQUIRE_EQUAL(mixer.layers()[0].entries.size(), 1U);
    BOOST_CHECK_EQUAL(mixer.layers()[0].entries[0].clip, WALK);
    BOOST_CHECK_CLOSE(at(mixer, LEG), 0.5009765625F * 8.0F, 1e-3F);
}

/**
 * A clip replaced before its fade began shows nothing, so the next fades from the one before it.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_clip_replaced_before_it_showed_leaves_the_chain_test) {
    const auto fades = boost::make_shared<Fades>(1.0F);
    fades->set({ .from = WAVE, .to = WALK }, 0.5F);
    Mixer mixer(fades);
    mixer.play(0, looped(WAVE));
    mixer.step(0.25F);
    mixer.play(0, looped(RUN));
    mixer.play(0, looped(WALK));

    const std::vector<Mixer::Entry>& entries = mixer.layers()[0].entries;
    BOOST_REQUIRE_EQUAL(entries.size(), 2U);
    BOOST_CHECK_EQUAL(entries[0].clip, WAVE);
    BOOST_CHECK_EQUAL(entries[1].clip, WALK);
    BOOST_CHECK_EQUAL(entries[1].fade, 0.5F);
}

/**
 * Two clips that key different joints fade each joint to and from the pose below.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_fade_returns_the_joints_only_the_old_clip_keyed_test) {
    Mixer mixer;
    mixer.play(0, looped(RUN));
    mixer.play(1, looped(BREATH));
    Mixer::Start wave = faded(looped(WAVE), 0.5F);
    wave.mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 0.0F, 1.0F });
    mixer.play(1, wave);
    mixer.step(0.25F);

    BOOST_CHECK_CLOSE(at(mixer, ARM), 70.0F, 1e-3F);
    BOOST_CHECK_CLOSE(at(mixer, CHEST), 45.125F, 1e-3F);
    mixer.step(0.25F);
    BOOST_CHECK_EQUAL(at(mixer, CHEST), 40.0F);
}

/**
 * An entry whose clip the model does not have moves nothing.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_clip_past_the_end_moves_nothing_test) {
    Mixer mixer;
    mixer.play(0, looped(12));
    mixer.step(0.5F);
    BOOST_CHECK_EQUAL(at(mixer, LEG), -4.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
