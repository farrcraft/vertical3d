/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Slider.h>

#include <cstdint>
#include <limits>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace rig = v3d::animation::rig;
using rig::constraint::Slider;
using v3d::animation::constraint::Space;
using Inherit = rig::Joint::Inherit;
using Property = rig::constraint::Mapping::Property;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t DIAL = 1;
constexpr std::uint16_t HEAD = 2;
constexpr std::uint16_t EAR = 3;

/**
 * A dial and a head on a body, and an ear on the head.
 **/
rig::Rig figure(float turned) {
    rig::Rig made;
    made.joints.resize(4);
    made.joints[BODY] = { .rotation = 0.2F };
    made.joints[DIAL] = { .parent = BODY, .rotation = turned };
    made.joints[HEAD] = { .parent = BODY, .translation = glm::vec2(1.0F, 5.0F), .rotation = 0.3F, .shear = glm::vec2(0.0F, 0.1F) };
    made.joints[EAR] = { .parent = HEAD, .rotation = 0.4F, .scale = glm::vec2(2.0F) };
    return made;
}

/**
 * Two seconds in which the head moves from 10 to 14 along x and shears from 0 to 0.4, and the ear
 * turns by a circle and a half from 1.
 **/
boost::shared_ptr<const rig::Clip> look() {
    using Path = rig::Clip::JointChannel::Path;
    rig::Clip clip;
    clip.name = "look";
    clip.duration = 2.0F;
    clip.joints = {
        { .joint = EAR, .path = Path::Rotation, .keys = { .times = { 0.0F, 2.0F }, .values = { glm::vec2(1.0F, 0.0F), glm::vec2(10.0F, 0.0F) } } },
        { .joint = HEAD, .path = Path::Translation, .keys = { .times = { 0.0F, 2.0F }, .values = { glm::vec2(10.0F, 0.0F), glm::vec2(14.0F, 0.0F) } } },
        { .joint = HEAD, .path = Path::Shear, .keys = { .times = { 0.0F, 2.0F }, .values = { glm::vec2(0.0F), glm::vec2(0.0F, 0.4F) } } }
    };
    clip.inherits = { { .joint = EAR, .keys = { .times = { 0.0F, 1.0F }, .values = { Inherit::Normal, Inherit::OnlyTranslation } } } };
    return boost::make_shared<rig::Clip>(clip);
}

/**
 * The whole of the clip over one radian of the dial.
 **/
Slider::Settings dialled() {
    return { .name = "look", .clip = look(), .source = Slider::Source{ .joint = DIAL, .property = Property::Rotation } };
}

rig::Solved solved(rig::Rig made, const Slider::Settings& settings) {
    made.constraints = { boost::make_shared<Slider>(settings) };
    rig::Solved out;
    rig::solve(made, rig::rest(made), 0, &out);
    return out;
}

/**
 * Whether the joints stand as a time of the clip has them, and keep what it does not key.
 **/
void checkFrame(const rig::Solved& pose, float time) {
    const rig::Pose::Joint& head = pose.local(HEAD);
    BOOST_CHECK_CLOSE(head.translation.x, 10.0F + (2.0F * time), 1e-3F);
    BOOST_CHECK_SMALL(head.translation.y, 1e-5F);
    BOOST_CHECK_SMALL(head.shear.y - (0.2F * time), 1e-5F);
    BOOST_CHECK_CLOSE(head.rotation, 0.3F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(EAR).rotation, 1.0F + (4.5F * time), 1e-3F);
    BOOST_CHECK(pose.local(EAR).scale == glm::vec2(2.0F));
    BOOST_CHECK(pose.local(EAR).inherit == (time < 1.0F ? Inherit::Normal : Inherit::OnlyTranslation));
}

BOOST_AUTO_TEST_SUITE(constraint_rig_slider_suite)

BOOST_AUTO_TEST_CASE(a_rig_joints_turn_picks_the_frame) {
    for (const float turned : { 0.0F, 0.25F, 0.8F, 1.0F }) {
        BOOST_TEST_CONTEXT("turned " << turned) {
            checkFrame(solved(figure(turned), dialled()), turned * 2.0F);
        }
    }
    checkFrame(solved(figure(1.4F), dialled()), 2.0F);
    checkFrame(solved(figure(-0.4F), dialled()), 0.0F);
    Slider::Settings settings = dialled();
    settings.source = Slider::Source{ .joint = DIAL, .property = Property::Rotation, .space = Space::World };
    checkFrame(solved(figure(0.3F), settings), 1.0F);
}

BOOST_AUTO_TEST_CASE(a_looping_rig_slider_wraps_past_the_ends_of_the_clip) {
    Slider::Settings settings = dialled();
    settings.loop = true;
    checkFrame(solved(figure(1.4F), settings), 0.8F);
    checkFrame(solved(figure(-0.4F), settings), 1.2F);
    // relative to its parent, a dial counts whole turns
    checkFrame(solved(figure(20.25F), settings), 0.5F);
    settings.source.reset();
    settings.time = 2.5F;
    checkFrame(solved(figure(0.0F), settings), 0.5F);
    settings.loop = false;
    checkFrame(solved(figure(0.0F), settings), 2.0F);
}

BOOST_AUTO_TEST_CASE(a_rig_slider_mixes_by_its_weight) {
    const rig::Solved pose = solved(figure(0.0F), { .name = "look", .clip = look(), .weight = 0.25F, .time = 0.5F });
    BOOST_CHECK_CLOSE(pose.local(HEAD).translation.x, 3.5F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(HEAD).translation.y, 3.75F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(HEAD).shear.y, 0.1F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(EAR).rotation, 0.4F + ((3.25F - 0.4F) * 0.25F), 1e-3F);
}

BOOST_AUTO_TEST_CASE(an_additive_rig_slider_adds_its_frames_change) {
    Slider::Settings settings{ .name = "look", .clip = look(), .time = 1.5F, .add = true };
    rig::Solved pose = solved(figure(0.0F), settings);
    BOOST_CHECK_CLOSE(pose.local(HEAD).translation.x, 4.0F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(HEAD).translation.y, 5.0F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(HEAD).rotation, 0.3F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(HEAD).shear.y, 0.4F, 1e-3F);
    // a turn past half a circle is added whole
    BOOST_CHECK_CLOSE(pose.local(EAR).rotation, 0.4F + 6.75F, 1e-3F);
    BOOST_CHECK(pose.local(EAR).scale == glm::vec2(2.0F));
    BOOST_CHECK(pose.local(EAR).inherit == Inherit::OnlyTranslation);

    settings.weight = 0.5F;
    settings.reference = 1.0F;
    settings.time = 0.5F;
    pose = solved(figure(0.0F), settings);
    BOOST_CHECK_CLOSE(pose.local(HEAD).translation.x, 0.5F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.local(EAR).rotation, 0.4F - 1.125F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_rig_slider_names_the_joints_it_reads_and_poses) {
    Slider::Settings settings = dialled();
    const std::vector<std::uint16_t> posed = { HEAD, EAR };
    BOOST_CHECK(Slider(settings).constraint().writes == posed);
    BOOST_CHECK(Slider(settings).constraint().reads == std::vector<std::uint16_t>{ DIAL });
    settings.source = Slider::Source{ .joint = HEAD };
    BOOST_CHECK(Slider(settings).constraint().reads.empty());
}

BOOST_AUTO_TEST_CASE(a_rig_slider_without_a_clip_or_a_finite_time_changes_nothing) {
    const auto unchanged = [](const Slider::Settings& settings) {
        const rig::Solved pose = solved(figure(0.5F), settings);
        BOOST_CHECK(pose.local(HEAD).translation == glm::vec2(1.0F, 5.0F));
        BOOST_CHECK_EQUAL(pose.local(EAR).rotation, 0.4F);
    };
    unchanged({ .name = "empty" });
    unchanged({ .name = "lost", .clip = look(), .time = std::numeric_limits<float>::quiet_NaN() });
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
