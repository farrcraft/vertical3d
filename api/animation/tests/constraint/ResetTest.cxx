/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/Spring.h>
#include <api/animation/Springs.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/rig/Clip.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

using v3d::animation::Clip;
using v3d::animation::Mixer;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::Spring;
using v3d::animation::Springs;
using v3d::animation::constraint::Physics;
namespace rig = v3d::animation::rig;

namespace {

/**
 * Two joints that each spring, and have been left swinging.
 **/
Springs swinging() {
    Skeleton made;
    made.joints.resize(2);
    made.constraints = { boost::make_shared<Physics>(Physics::Settings{ .joint = 0 }), boost::make_shared<Physics>(Physics::Settings{ .joint = 1 }) };
    Springs springs;
    Solved out;
    v3d::animation::step(made, v3d::animation::rest(made), { .seconds = 0.1F }, &springs, &out);
    v3d::animation::step(made, v3d::animation::rest(made), { .seconds = 0.1F }, &springs, &out);
    return springs;
}

bool atRest(const Springs& springs, std::size_t constraint) {
    return springs.at(constraint).state == Spring::State::Rest;
}

/**
 * A clip of a second that resets one constraint half way, and every one at its end.
 **/
template <typename Played>
std::vector<Played> clips() {
    Played clip;
    clip.duration = 1.0F;
    clip.constraints.resets = { { .constraint = 1, .time = 0.5F }, { .time = 1.0F } };
    return { clip, Played{} };
}

std::ptrdiff_t resetsIn(const Mixer& mixer) {
    return std::ranges::count(mixer.notices(), Mixer::Notice::Kind::Reset, &Mixer::Notice::kind);
}

template <typename Played>
void checkResets() {
    const std::vector<Played> played = clips<Played>();
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = 1.0F });
    Springs springs = swinging();
    mixer.step(0.4F, played);
    springs.reset(mixer, played);
    BOOST_CHECK(!atRest(springs, 0) && !atRest(springs, 1));
    mixer.step(0.2F, played);
    springs.reset(mixer, played);
    BOOST_CHECK(!atRest(springs, 0) && atRest(springs, 1));
    mixer.step(0.5F, played);
    springs.reset(mixer, played);
    BOOST_CHECK(atRest(springs, 0) && atRest(springs, 1));
    // a clip that holds its end does not pass the key again
    mixer.step(0.5F, played);
    BOOST_CHECK_EQUAL(resetsIn(mixer), 0);
}

BOOST_AUTO_TEST_SUITE(constraint_reset_suite)

BOOST_AUTO_TEST_CASE(a_clip_resets_the_springs_as_its_key_is_passed) {
    checkResets<Clip>();
    checkResets<rig::Clip>();
}

BOOST_AUTO_TEST_CASE(a_reset_is_listed_when_it_is_passed) {
    const std::vector<Clip> played = clips<Clip>();
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = 1.0F });
    mixer.step(0.75F, played);
    BOOST_REQUIRE_EQUAL(resetsIn(mixer), 1);
    const auto found = std::ranges::find(mixer.notices(), Mixer::Notice::Kind::Reset, &Mixer::Notice::kind);
    BOOST_CHECK_CLOSE(found->at, 0.5F, 1e-3F);
    BOOST_CHECK_EQUAL(found->key, 0U);
}

BOOST_AUTO_TEST_CASE(a_loop_resets_on_every_loop) {
    const std::vector<Clip> played = clips<Clip>();
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = 1.0F, .loops = true });
    mixer.step(3.25F, played);
    BOOST_CHECK_EQUAL(resetsIn(mixer), 6);
}

BOOST_AUTO_TEST_CASE(a_reset_follows_the_event_threshold_in_a_fade) {
    const std::vector<Clip> played = clips<Clip>();
    for (const float threshold : { 0.0F, 1.0F }) {
        Mixer mixer;
        mixer.play(0, { .clip = 0, .end = 1.0F, .eventThreshold = threshold });
        mixer.step(0.25F, played);
        mixer.play(0, { .clip = 1, .end = 1.0F, .fade = 1.0F });
        mixer.step(0.5F, played);
        BOOST_CHECK_EQUAL(resetsIn(mixer), threshold > 0.0F ? 1 : 0);
    }
}

BOOST_AUTO_TEST_CASE(one_constraint_is_reset_alone) {
    Springs springs = swinging();
    springs.reset(0);
    BOOST_CHECK(atRest(springs, 0) && !atRest(springs, 1));
    // one there is no spring for changes nothing
    springs.reset(7);
    BOOST_CHECK(!atRest(springs, 1) && atRest(springs, 7));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
