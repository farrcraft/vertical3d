/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Space.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Follow.h"

using v3d::animation::Channel;
using v3d::animation::Clip;
using v3d::animation::Pose;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Follow;
using v3d::animation::constraint::Slider;
using v3d::animation::constraint::Space;
using Property = v3d::animation::constraint::Mapping::Property;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t DIAL = 1;
constexpr std::uint16_t HAND = 2;
constexpr std::uint16_t THUMB = 3;

glm::quat about(float angle) {
    return glm::angleAxis(angle, glm::vec3(0.0F, 0.0F, 1.0F));
}

/**
 * A dial and a hand on a body, and a thumb on the hand.
 **/
Skeleton figure(float turned) {
    Skeleton made;
    made.joints.resize(4);
    made.joints[BODY].rotation = about(0.2F);
    made.joints[DIAL].parent = BODY;
    made.joints[DIAL].rotation = about(turned);
    made.joints[HAND].parent = BODY;
    made.joints[HAND].translation = glm::vec3(1.0F, 5.0F, 0.0F);
    made.joints[HAND].rotation = about(0.3F);
    made.joints[THUMB].parent = HAND;
    made.joints[THUMB].rotation = about(0.1F);
    return made;
}

/**
 * Two seconds in which the hand moves from 10 to 14 along x, and the thumb turns from 0.5 to 1.5.
 **/
boost::shared_ptr<const Clip> grip() {
    const auto turn = [](float angle) {
        const glm::quat rotation = about(angle);
        return glm::vec4(rotation.x, rotation.y, rotation.z, rotation.w);
    };
    Clip clip;
    clip.name = "grip";
    clip.duration = 2.0F;
    clip.channels = {
        { .joint = THUMB, .path = Channel::Path::Rotation, .times = { 0.0F, 2.0F }, .values = { turn(0.5F), turn(1.5F) } },
        { .joint = HAND, .path = Channel::Path::Translation, .times = { 0.0F, 2.0F }, .values = { glm::vec4(10.0F, 0.0F, 0.0F, 0.0F), glm::vec4(14.0F, 0.0F, 0.0F, 0.0F) } }
    };
    return boost::make_shared<Clip>(clip);
}

/**
 * The whole of the clip over one radian of the dial.
 **/
Slider::Settings dialled() {
    return { .name = "grip", .clip = grip(), .source = Slider::Source{ .joint = DIAL, .property = Property::RotationZ } };
}

Solved solved(Skeleton skeleton, const Slider::Settings& settings) {
    skeleton.constraints = { boost::make_shared<Slider>(settings) };
    Solved out;
    v3d::animation::solve(skeleton, v3d::animation::rest(skeleton), &out);
    return out;
}

void checkTurn(const glm::quat& actual, float expected) {
    BOOST_CHECK_CLOSE(std::abs(glm::dot(actual, about(expected))), 1.0F, 1e-3F);
}

/**
 * Whether the joints stand as a time of the clip has them, and keep what it does not key.
 **/
void checkFrame(const Solved& pose, float time) {
    BOOST_CHECK_SMALL(glm::length(pose.local(HAND).translation - glm::vec3(10.0F + (2.0F * time), 0.0F, 0.0F)), 1e-4F);
    checkTurn(pose.local(HAND).rotation, 0.3F);
    checkTurn(pose.local(THUMB).rotation, 0.5F + (0.5F * time));
    BOOST_CHECK_SMALL(glm::length(pose.local(THUMB).translation), 1e-6F);
}

BOOST_AUTO_TEST_SUITE(constraint_slider_suite)

BOOST_AUTO_TEST_CASE(a_joints_turn_picks_the_frame) {
    for (const float turned : { 0.0F, 0.25F, 0.8F, 1.0F }) {
        BOOST_TEST_CONTEXT("turned " << turned) {
            checkFrame(solved(figure(turned), dialled()), turned * 2.0F);
        }
    }
    checkFrame(solved(figure(1.4F), dialled()), 2.0F);
    checkFrame(solved(figure(-0.4F), dialled()), 0.0F);
}

BOOST_AUTO_TEST_CASE(a_range_of_a_turn_is_taken_onto_a_part_of_the_clip) {
    Slider::Settings settings = dialled();
    settings.inputStart = 2.0F;
    settings.inputEnd = 5.0F;
    settings.timeStart = 1.5F;
    settings.timeEnd = 0.5F;
    // past half a circle, and backwards through the clip
    checkFrame(solved(figure(2.0F), settings), 1.5F);
    checkFrame(solved(figure(4.1F), settings), 0.8F);
    checkFrame(solved(figure(5.0F), settings), 0.5F);
}

BOOST_AUTO_TEST_CASE(a_slider_reads_its_source_in_either_space) {
    Slider::Settings settings = dialled();
    Slider::Source source{ .joint = DIAL, .property = Property::RotationZ, .space = Space::World };
    settings.source = source;
    checkFrame(solved(figure(0.3F), settings), 1.0F);
    source.rest = about(0.4F);
    settings.source = source;
    checkFrame(solved(figure(0.3F), settings), 0.2F);
}

BOOST_AUTO_TEST_CASE(a_slider_with_no_source_shows_the_frame_at_its_time) {
    Slider::Settings settings{ .name = "grip", .clip = grip(), .time = 0.6F };
    checkFrame(solved(figure(0.0F), settings), 0.6F);
    settings.time = 2.5F;
    checkFrame(solved(figure(0.0F), settings), 2.0F);
    settings.time = -0.5F;
    checkFrame(solved(figure(0.0F), settings), 0.0F);
}

BOOST_AUTO_TEST_CASE(a_looping_slider_wraps_past_the_ends_of_the_clip) {
    Slider::Settings settings{ .name = "grip", .clip = grip(), .time = 2.5F, .loop = true };
    checkFrame(solved(figure(0.0F), settings), 0.5F);
    settings.time = -0.5F;
    checkFrame(solved(figure(0.0F), settings), 1.5F);

    // a source goes on past its range at the same rate
    settings = dialled();
    settings.loop = true;
    checkFrame(solved(figure(1.4F), settings), 0.8F);
    checkFrame(solved(figure(-0.4F), settings), 1.2F);
}

BOOST_AUTO_TEST_CASE(a_slider_mixes_by_its_weight) {
    const Slider::Settings settings{ .name = "grip", .clip = grip(), .weight = 0.25F, .time = 1.0F };
    const Solved pose = solved(figure(0.0F), settings);
    BOOST_CHECK_SMALL(glm::length(pose.local(HAND).translation - glm::vec3(3.75F, 3.75F, 0.0F)), 1e-4F);
    checkTurn(pose.local(THUMB).rotation, 0.1F + (0.9F * 0.25F));
}

BOOST_AUTO_TEST_CASE(an_additive_slider_adds_its_frames_change) {
    Slider::Settings settings{ .name = "grip", .clip = grip(), .time = 1.5F, .add = true };
    Solved pose = solved(figure(0.0F), settings);
    BOOST_CHECK_SMALL(glm::length(pose.local(HAND).translation - glm::vec3(4.0F, 5.0F, 0.0F)), 1e-4F);
    checkTurn(pose.local(HAND).rotation, 0.3F);
    checkTurn(pose.local(THUMB).rotation, 0.1F + 0.75F);

    settings.weight = 0.5F;
    pose = solved(figure(0.0F), settings);
    BOOST_CHECK_SMALL(glm::length(pose.local(HAND).translation - glm::vec3(2.5F, 5.0F, 0.0F)), 1e-4F);
    checkTurn(pose.local(THUMB).rotation, 0.1F + 0.375F);

    // measured from the middle of the clip, the change runs both ways
    settings.weight = 1.0F;
    settings.reference = 1.0F;
    settings.time = 0.5F;
    pose = solved(figure(0.0F), settings);
    BOOST_CHECK_SMALL(glm::length(pose.local(HAND).translation - glm::vec3(0.0F, 5.0F, 0.0F)), 1e-4F);
    checkTurn(pose.local(THUMB).rotation, 0.1F - 0.25F);
    settings.time = 1.0F;
    BOOST_CHECK_SMALL(glm::length(solved(figure(0.0F), settings).local(HAND).translation - glm::vec3(1.0F, 5.0F, 0.0F)), 1e-4F);
}

BOOST_AUTO_TEST_CASE(a_clip_keys_a_sliders_time) {
    Skeleton made = figure(0.0F);
    made.constraints = { boost::make_shared<Slider>(Slider::Settings{ .name = "grip", .clip = grip() }) };
    Clip played;
    played.constraints.numbers = { { .constraint = 0, .index = Slider::TIME, .times = { 0.0F, 1.0F }, .values = { 0.0F, 4.0F } } };
    played.constraints.switches = { { .constraint = 0, .index = Slider::LOOP, .times = { 0.0F, 0.6F }, .values = { false, true } } };
    Pose pose = v3d::animation::rest(made);
    Solved out;
    for (const auto& [time, frame] : std::vector<std::pair<float, float>>{ { 0.25F, 1.0F }, { 0.55F, 2.0F }, { 0.75F, 1.0F } }) {
        BOOST_TEST_CONTEXT("at " << time) {
            v3d::animation::sample(played, time, &pose);
            v3d::animation::solve(made, pose, &out);
            checkFrame(out, frame);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_slider_follows_the_constraints_before_it) {
    Slider::Settings settings = dialled();
    settings.source = Slider::Source{ .joint = DIAL };
    settings.inputEnd = 10.0F;
    Skeleton made = figure(0.0F);
    made.joints[BODY].rotation = about(0.0F);
    const auto slider = boost::make_shared<Slider>(settings);
    const auto follow = Follow::make(DIAL, HAND);
    Solved out;
    made.constraints = { follow, slider };
    v3d::animation::solve(made, v3d::animation::rest(made), &out);
    checkFrame(out, 0.2F);
    made.constraints = { slider, follow };
    v3d::animation::solve(made, v3d::animation::rest(made), &out);
    checkFrame(out, 0.0F);
}

BOOST_AUTO_TEST_CASE(a_slider_names_the_joints_it_reads_and_poses) {
    Slider::Settings settings = dialled();
    const std::vector<std::uint16_t> posed = { HAND, THUMB };
    BOOST_CHECK(Slider(settings).constraint().writes == posed);
    BOOST_CHECK(Slider(settings).constraint().reads == std::vector<std::uint16_t>{ DIAL });
    settings.source = Slider::Source{ .joint = THUMB };
    BOOST_CHECK(Slider(settings).constraint().reads.empty());
    settings.source.reset();
    BOOST_CHECK(Slider(settings).constraint().reads.empty());
}

BOOST_AUTO_TEST_CASE(a_slider_without_a_clip_or_a_finite_time_changes_nothing) {
    const auto unchanged = [](const Slider::Settings& settings) {
        const Solved pose = solved(figure(0.5F), settings);
        BOOST_CHECK(pose.local(HAND).translation == glm::vec3(1.0F, 5.0F, 0.0F));
        BOOST_CHECK(pose.local(THUMB).rotation == about(0.1F));
    };
    unchanged({ .name = "empty" });
    unchanged({ .name = "still", .clip = boost::make_shared<Clip>() });
    Slider::Settings settings = dialled();
    settings.timeEnd = std::numeric_limits<float>::quiet_NaN();
    unchanged(settings);
    unchanged({ .name = "lost", .clip = grip(), .time = std::numeric_limits<float>::infinity() });
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
