/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Layers.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/tests/rig/constraint/Idle.h>

#include <cstdint>
#include <limits>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include "Follow.h"

using v3d::animation::Channel;
using v3d::animation::Clip;
using v3d::animation::Mixer;
using v3d::animation::Pose;
using v3d::animation::Skeleton;
using v3d::animation::constraint::Constraint;
using v3d::animation::constraint::Follow;
using v3d::animation::constraint::Keys;
using v3d::animation::constraint::Values;
using v3d::animation::rig::constraint::Idle;
namespace rig = v3d::animation::rig;

namespace {

constexpr std::uint16_t LEG = 0;
constexpr std::uint16_t ARM = 1;

/**
 * Two joints with a follower on each, in the joints' order.
 **/
Skeleton skeleton() {
    Skeleton made;
    made.joints.resize(3);
    made.constraints = { Follow::make(LEG, 2), Follow::make(ARM, 2) };
    return made;
}

/**
 * Keys that take a constraint's offset from one value to another over a second, and set its flip.
 **/
Keys keys(std::uint16_t constraint, float from, float to, bool flip) {
    return { .numbers = { { .constraint = constraint, .index = Follow::OFFSET, .times = { 0.0F, 1.0F }, .values = { from, to } } },
        .switches = { { .constraint = constraint, .index = Follow::FLIP, .times = { 0.0F }, .values = { flip } } } };
}

/**
 * A clip that keys one constraint.
 **/
Clip keyed(std::uint16_t constraint, float from, float to, bool flip) {
    return { .name = "keyed", .duration = 1.0F, .channels = {}, .constraints = keys(constraint, from, to, flip) };
}

/**
 * The values a mixer gives the constraints over their setup.
 **/
std::vector<Values> played(const Mixer& mixer, const std::vector<Clip>& clips) {
    Pose pose = v3d::animation::rest(skeleton());
    v3d::animation::sample(mixer, clips, &pose);
    return pose.constraints;
}

/**
 * A rig with a constraint on each of two joints, holding the numbers and switches a follower does.
 **/
rig::Rig figure() {
    rig::Rig made;
    made.joints.resize(2);
    for (const std::uint16_t joint : { LEG, ARM }) {
        made.constraints.push_back(
            boost::make_shared<Idle>(Constraint{ .name = "idle", .writes = { joint }, .numbers = { 1.0F, 0.0F }, .switches = { true, false } }));
    }
    return made;
}

rig::Clip figureClip(const Keys& of) {
    rig::Clip clip;
    clip.duration = 1.0F;
    clip.constraints = of;
    return clip;
}

std::vector<Values> played(const Mixer& mixer, const std::vector<rig::Clip>& clips) {
    const rig::Rig made = figure();
    rig::Pose pose = rig::rest(made);
    rig::sample(made, mixer, clips, &pose);
    return pose.constraints;
}

/**
 * A mixer a quarter of the way through a fade from its first clip to its second.
 **/
Mixer fading() {
    Mixer mixer;
    mixer.play(0, { .clip = 0 });
    mixer.play(0, { .clip = 1, .fade = 1.0F });
    mixer.step(0.25F);
    return mixer;
}

BOOST_AUTO_TEST_SUITE(constraint_values_suite)

BOOST_AUTO_TEST_CASE(a_weight_is_held_between_nothing_and_all) {
    Values values{ .numbers = { 3.0F }, .switches = { true } };
    BOOST_CHECK_EQUAL(values.weight(), 1.0F);
    BOOST_CHECK(values.on());
    values.numbers[Values::WEIGHT] = -1.0F;
    BOOST_CHECK_EQUAL(values.weight(), 0.0F);
    values.numbers[Values::WEIGHT] = std::numeric_limits<float>::quiet_NaN();
    BOOST_CHECK_EQUAL(values.weight(), 0.0F);
    BOOST_CHECK_EQUAL(Values().weight(), 0.0F);
    BOOST_CHECK(!Values().on());
}

BOOST_AUTO_TEST_CASE(a_rest_pose_holds_the_setup) {
    const Pose pose = v3d::animation::rest(skeleton());
    BOOST_REQUIRE_EQUAL(pose.constraints.size(), 2U);
    BOOST_CHECK_EQUAL(pose.constraints[ARM].joint, ARM);
    BOOST_CHECK_EQUAL(pose.constraints[ARM].weight(), 1.0F);
    BOOST_CHECK(pose.constraints[ARM].on());
    BOOST_CHECK_EQUAL(pose.constraints[ARM].numbers.size(), 2U);
}

BOOST_AUTO_TEST_CASE(a_clip_keys_numbers_and_switches) {
    Pose pose = v3d::animation::rest(skeleton());
    Clip clip = keyed(ARM, 2.0F, 4.0F, true);
    v3d::animation::sample(clip, 0.5F, &pose);
    BOOST_CHECK_EQUAL(pose.constraints[ARM].numbers[Follow::OFFSET], 3.0F);
    BOOST_CHECK(pose.constraints[ARM].switches[Follow::FLIP]);
    // what the clip does not key stays
    BOOST_CHECK_EQUAL(pose.constraints[ARM].weight(), 1.0F);
    BOOST_CHECK_EQUAL(pose.constraints[LEG].numbers[Follow::OFFSET], 0.0F);
    BOOST_CHECK(!pose.constraints[LEG].switches[Follow::FLIP]);

    clip.constraints.numbers[0].interpolation = Channel::Interpolation::Step;
    v3d::animation::sample(clip, 0.5F, &pose);
    BOOST_CHECK_EQUAL(pose.constraints[ARM].numbers[Follow::OFFSET], 2.0F);

    clip.constraints.numbers[0].interpolation = Channel::Interpolation::CubicSpline;
    clip.constraints.numbers[0].values = { 0.0F, 2.0F, 8.0F, 8.0F, 4.0F, 0.0F };
    v3d::animation::sample(clip, 0.25F, &pose);
    // the Hermite cubic from 2 to 4 with a slope of 8 at both ends
    BOOST_CHECK_CLOSE(pose.constraints[ARM].numbers[Follow::OFFSET], 3.0625F, 1e-3F);
    v3d::animation::sample(clip, 1.0F, &pose);
    BOOST_CHECK_EQUAL(pose.constraints[ARM].numbers[Follow::OFFSET], 4.0F);
}

BOOST_AUTO_TEST_CASE(a_key_of_what_is_not_there_is_skipped) {
    Pose pose = v3d::animation::rest(skeleton());
    Clip clip = keyed(7, 2.0F, 4.0F, true);
    v3d::animation::sample(clip, 0.5F, &pose);
    clip = keyed(ARM, 2.0F, 4.0F, true);
    clip.constraints.numbers[0].index = 2;
    clip.constraints.switches[0].index = 2;
    v3d::animation::sample(clip, 0.5F, &pose);
    clip = keyed(ARM, 2.0F, 4.0F, true);
    clip.constraints.numbers[0].values.pop_back();
    clip.constraints.switches[0].values.clear();
    v3d::animation::sample(clip, 0.5F, &pose);
    BOOST_CHECK_EQUAL(pose.constraints[ARM].numbers[Follow::OFFSET], 0.0F);
    BOOST_CHECK(!pose.constraints[ARM].switches[Follow::FLIP]);
}

BOOST_AUTO_TEST_CASE(two_poses_values_blend) {
    Pose to = v3d::animation::rest(skeleton());
    const Pose from = to;
    to.constraints[ARM].numbers[Follow::OFFSET] = 4.0F;
    to.constraints[ARM].switches[Follow::FLIP] = true;
    const Pose quarter = v3d::animation::blend(from, to, 0.25F);
    BOOST_CHECK_EQUAL(quarter.constraints[ARM].numbers[Follow::OFFSET], 1.0F);
    BOOST_CHECK(!quarter.constraints[ARM].switches[Follow::FLIP]);
    const Pose most = v3d::animation::blend(from, to, 0.75F);
    BOOST_CHECK_EQUAL(most.constraints[ARM].numbers[Follow::OFFSET], 3.0F);
    BOOST_CHECK(most.constraints[ARM].switches[Follow::FLIP]);
    // a mask weighs a constraint as the joint it poses
    const std::vector<float> leg{ 1.0F, 0.0F, 0.0F };
    BOOST_CHECK_EQUAL(v3d::animation::blend(from, to, leg, 1.0F).constraints[ARM].numbers[Follow::OFFSET], 0.0F);
    const std::vector<float> arm{ 0.0F, 0.5F, 0.0F };
    BOOST_CHECK_EQUAL(v3d::animation::blend(from, to, arm, 1.0F).constraints[ARM].numbers[Follow::OFFSET], 2.0F);
}

BOOST_AUTO_TEST_CASE(a_change_of_values_adds) {
    const Pose reference = v3d::animation::rest(skeleton());
    Pose pose = reference;
    pose.constraints[ARM].numbers[Follow::OFFSET] = 4.0F;
    pose.constraints[ARM].switches[Follow::FLIP] = true;
    Pose base = reference;
    base.constraints[ARM].numbers[Follow::OFFSET] = 10.0F;
    const Pose sum = v3d::animation::add(base, v3d::animation::difference(pose, reference), 0.5F);
    BOOST_CHECK_EQUAL(sum.constraints[ARM].numbers[Follow::OFFSET], 12.0F);
    BOOST_CHECK_EQUAL(sum.constraints[ARM].weight(), 1.0F);
    BOOST_CHECK(!sum.constraints[ARM].switches[Follow::FLIP]);
}

BOOST_AUTO_TEST_CASE(a_fade_mixes_numbers_and_changes_switches_at_once) {
    const std::vector<Clip> clips{ keyed(ARM, 4.0F, 4.0F, false), keyed(ARM, 8.0F, 8.0F, true) };
    const std::vector<Values> values = played(fading(), clips);
    BOOST_CHECK_EQUAL(values[ARM].numbers[Follow::OFFSET], 5.0F);
    BOOST_CHECK(values[ARM].switches[Follow::FLIP]);

    // a switch only the clip fading out keys shows the layers below at once
    const std::vector<Clip> reversed{ keyed(ARM, 4.0F, 4.0F, true), Clip{ .name = "still", .duration = 0.0F, .channels = {} } };
    const std::vector<Values> gone = played(fading(), reversed);
    BOOST_CHECK_EQUAL(gone[ARM].numbers[Follow::OFFSET], 3.0F);
    BOOST_CHECK(!gone[ARM].switches[Follow::FLIP]);
}

BOOST_AUTO_TEST_CASE(a_layer_reaches_constraints_through_its_mask) {
    Clip both = keyed(LEG, 4.0F, 4.0F, true);
    const Clip arm = keyed(ARM, 4.0F, 4.0F, true);
    both.constraints.numbers.push_back(arm.constraints.numbers[0]);
    both.constraints.switches.push_back(arm.constraints.switches[0]);
    Mixer mixer;
    mixer.play(0, { .clip = 0, .weight = 0.25F, .mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 0.0F, 1.0F }) });
    const std::vector<Values> values = played(mixer, std::vector<Clip>{ both });
    BOOST_CHECK_EQUAL(values[LEG].numbers[Follow::OFFSET], 0.0F);
    BOOST_CHECK(!values[LEG].switches[Follow::FLIP]);
    BOOST_CHECK_EQUAL(values[ARM].numbers[Follow::OFFSET], 1.0F);
    BOOST_CHECK(values[ARM].switches[Follow::FLIP]);
}

BOOST_AUTO_TEST_CASE(an_additive_layer_adds_its_change) {
    const std::vector<Clip> clips{ keyed(ARM, 10.0F, 10.0F, false), keyed(ARM, 1.0F, 3.0F, true) };
    Mixer mixer;
    mixer.play(0, { .clip = 0 });
    mixer.play(1, { .clip = 1, .end = 1.0F, .adds = true });
    mixer.step(0.5F);
    const std::vector<Values> values = played(mixer, clips);
    BOOST_CHECK_EQUAL(values[ARM].numbers[Follow::OFFSET], 11.0F);
    BOOST_CHECK_EQUAL(values[ARM].weight(), 1.0F);
    BOOST_CHECK(values[ARM].switches[Follow::FLIP]);
}

BOOST_AUTO_TEST_CASE(a_rig_mixes_values_as_a_skeleton_does) {
    const std::vector<rig::Clip> clips{ figureClip(keys(ARM, 4.0F, 4.0F, false)), figureClip(keys(ARM, 8.0F, 8.0F, true)) };
    const std::vector<Values> faded = played(fading(), clips);
    BOOST_CHECK_EQUAL(faded[ARM].numbers[Follow::OFFSET], 5.0F);
    BOOST_CHECK(faded[ARM].switches[Follow::FLIP]);

    Mixer masked;
    masked.play(0, { .clip = 1, .mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 1.0F, 0.0F }) });
    BOOST_CHECK_EQUAL(played(masked, clips)[ARM].numbers[Follow::OFFSET], 0.0F);
    BOOST_CHECK(!played(masked, clips)[ARM].switches[Follow::FLIP]);

    Mixer added;
    added.play(0, { .clip = 0 });
    added.play(1, { .clip = 2, .end = 1.0F, .adds = true });
    added.step(0.5F);
    std::vector<rig::Clip> rising = clips;
    rising.push_back(figureClip(keys(ARM, 1.0F, 3.0F, false)));
    BOOST_CHECK_EQUAL(played(added, rising)[ARM].numbers[Follow::OFFSET], 5.0F);
}

BOOST_AUTO_TEST_CASE(two_rig_poses_values_blend) {
    const rig::Rig made = figure();
    const rig::Pose from = rig::rest(made);
    rig::Pose to = from;
    rig::sample(made, figureClip(keys(ARM, 4.0F, 4.0F, true)), 0.0F, &to);
    BOOST_CHECK(to.constraints[ARM].switches[Follow::FLIP]);
    const rig::Pose quarter = rig::blend(from, to, 0.25F);
    BOOST_CHECK_EQUAL(quarter.constraints[ARM].numbers[Follow::OFFSET], 1.0F);
    BOOST_CHECK(!quarter.constraints[ARM].switches[Follow::FLIP]);
    const rig::Pose most = rig::blend(from, to, 0.75F);
    BOOST_CHECK_EQUAL(most.constraints[ARM].numbers[Follow::OFFSET], 3.0F);
    BOOST_CHECK(most.constraints[ARM].switches[Follow::FLIP]);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
