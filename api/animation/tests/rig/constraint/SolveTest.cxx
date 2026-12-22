/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Subject.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/common.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;
using v3d::animation::constraint::Constraint;
using v3d::animation::constraint::Values;
using Inherit = rig::Joint::Inherit;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t ARM = 1;
constexpr std::uint16_t HAND = 2;
constexpr std::uint16_t BALL = 3;

/**
 * Puts one joint where another stands, by the weight.
 **/
class Follow final : public rig::constraint::Solver {
 public:
    using Solver::Solver;

    static boost::shared_ptr<const rig::constraint::Solver> make(std::uint16_t joint, std::uint16_t target, float weight = 1.0F) {
        return boost::make_shared<Follow>(Constraint{ .name = "follow", .reads = { target }, .writes = { joint }, .numbers = { weight } });
    }

    void solve(const Values& values, const rig::constraint::Subject& /*subject*/, rig::Solved* pose) const override {
        const std::uint16_t joint = constraint().writes.front();
        glm::mat3 world = pose->world(joint);
        world[2] = glm::mix(world[2], pose->world(constraint().reads.front())[2], values.weight());
        pose->place(joint, world);
    }
};

/**
 * A body, an arm on it, a hand on the arm and a ball apart, each turned, scaled and sheared. The
 * hand shows a region.
 **/
rig::Rig figure() {
    rig::Rig made;
    made.joints.resize(4);
    made.joints[BODY] = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 0.5F, .scale = glm::vec2(2.0F, 0.7F), .shear = glm::vec2(0.1F, 0.3F) };
    made.joints[ARM] = { .parent = BODY, .translation = glm::vec2(3.0F, 0.0F), .rotation = -0.8F, .scale = glm::vec2(1.2F, 1.5F) };
    made.joints[HAND] = { .parent = ARM, .translation = glm::vec2(1.0F, 0.5F), .rotation = 0.2F };
    made.joints[BALL] = { .translation = glm::vec2(-4.0F, 6.0F) };
    made.images.resize(1);
    rig::attachment::Region palm;
    palm.images.images = { 0 };
    palm.size = glm::vec2(2.0F);
    made.attachments = { palm, rig::attachment::Point{} };
    made.slots.resize(2);
    made.skins.resize(2);
    for (const std::uint16_t slot : { std::uint16_t{ 0 }, std::uint16_t{ 1 } }) {
        made.slots[slot].joint = HAND;
        made.slots[slot].names = { "shown" };
        made.slots[slot].attachment = 0;
        made.skins[0].attachments[{ slot, std::uint16_t{ 0 } }] = slot;
    }
    return made;
}

rig::Solved solved(const rig::Rig& made, std::size_t skin = 0) {
    rig::Solved out;
    rig::solve(made, rig::rest(made), skin, &out);
    return out;
}

glm::vec2 at(const rig::Solved& pose, std::size_t joint) {
    return glm::vec2(pose.world(joint)[2]);
}

void checkNear(const glm::vec2& actual, const glm::vec2& expected) {
    BOOST_CHECK_SMALL(actual.x - expected.x, 1e-4F);
    BOOST_CHECK_SMALL(actual.y - expected.y, 1e-4F);
}

void checkNear(const glm::mat3& actual, const glm::mat3& expected) {
    for (glm::length_t column = 0; column < 3; column++) {
        checkNear(glm::vec2(actual[column]), glm::vec2(expected[column]));
    }
}

BOOST_AUTO_TEST_SUITE(constraint_rig_suite)

BOOST_AUTO_TEST_CASE(no_constraint_gives_the_same_joints) {
    const rig::Rig made = figure();
    std::vector<glm::mat3> before;
    rig::world(made, rig::rest(made), &before);
    BOOST_CHECK(solved(made).worlds() == before);
}

BOOST_AUTO_TEST_CASE(rig_constraints_solve_in_the_order_listed) {
    rig::Rig made = figure();
    const rig::Solved before = solved(made);
    made.constraints = { Follow::make(BALL, BODY), Follow::make(HAND, BALL) };
    checkNear(at(solved(made), HAND), at(before, BODY));
    made.constraints = { Follow::make(HAND, BALL), Follow::make(BALL, BODY) };
    checkNear(at(solved(made), HAND), at(before, BALL));
}

BOOST_AUTO_TEST_CASE(a_rig_constraint_mixes_by_its_weight) {
    rig::Rig made = figure();
    const rig::Solved before = solved(made);
    made.constraints = { Follow::make(HAND, BALL, 0.5F) };
    checkNear(at(solved(made), HAND), (at(before, HAND) + at(before, BALL)) * 0.5F);
    made.constraints = { Follow::make(HAND, BALL, 0.0F) };
    BOOST_CHECK(solved(made).worlds() == before.worlds());
}

BOOST_AUTO_TEST_CASE(a_constraint_another_skin_owns_is_off) {
    rig::Rig made = figure();
    made.constraints = { Follow::make(HAND, BALL) };
    made.skins[1].constraints = { 0 };
    BOOST_CHECK(solved(made, 0).worlds() == solved(figure()).worlds());
    BOOST_CHECK(solved(made, 9).worlds() == solved(figure()).worlds());
    checkNear(at(solved(made, 1), HAND), at(solved(made, 1), BALL));
}

BOOST_AUTO_TEST_CASE(a_place_in_the_rig_holds_whatever_is_inherited) {
    for (const Inherit inherit :
        { Inherit::Normal, Inherit::OnlyTranslation, Inherit::NoRotationOrReflection, Inherit::NoScale, Inherit::NoScaleOrReflection }) {
        for (const float mirror : { 1.0F, -1.0F }) {
            BOOST_TEST_CONTEXT("inherit " << static_cast<int>(inherit) << ", mirror " << mirror) {
                rig::Rig made = figure();
                made.joints[BODY].scale.y *= mirror;
                made.joints[ARM].inherit = inherit;
                rig::Solved pose = solved(made);
                const glm::mat3 there(glm::vec3(0.5F, 1.5F, 0.0F), glm::vec3(1.0F, -0.3F, 0.0F), glm::vec3(7.0F, 8.0F, 1.0F));
                pose.place(ARM, there);
                BOOST_CHECK(pose.world(ARM) == there);
                BOOST_CHECK(pose.local(ARM).inherit == inherit);
                // its local transform composes to where it was put, and the hand is carried there
                const glm::mat3 hand = pose.world(HAND);
                pose.place(ARM, rig::Pose::Joint(pose.local(ARM)));
                checkNear(pose.world(ARM), there);
                checkNear(pose.world(HAND), hand);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_place_in_the_rig_keeps_the_nearest_turn) {
    rig::Rig made = figure();
    made.joints[ARM].rotation = 7.0F;
    rig::Solved pose = solved(made);
    pose.place(ARM, glm::mat3(pose.world(ARM)));
    BOOST_CHECK_CLOSE(pose.local(ARM).rotation, 7.0F, 1e-2F);
    checkNear(pose.local(ARM).scale, made.joints[ARM].scale);
}

BOOST_AUTO_TEST_CASE(a_joint_under_a_flat_joint_stands_where_it_is_put) {
    rig::Rig made = figure();
    made.joints[BODY].scale = glm::vec2(0.0F);
    rig::Solved pose = solved(made);
    pose.place(ARM, glm::mat3(1.0F));
    BOOST_CHECK(pose.world(ARM) == glm::mat3(1.0F));
    BOOST_CHECK_EQUAL(pose.local(ARM).rotation, made.joints[ARM].rotation);
}

BOOST_AUTO_TEST_CASE(a_figure_is_drawn_from_its_solved_joints) {
    rig::Rig made = figure();
    const rig::Pose pose = rig::rest(made);
    std::vector<rig::Part> before;
    rig::parts(made, pose, 0, &before);
    std::vector<rig::Part> after;
    rig::parts(made, pose, solved(made), 0, &after);
    BOOST_REQUIRE_EQUAL(before.size(), 1U);
    BOOST_REQUIRE_EQUAL(after.size(), 1U);
    BOOST_CHECK(after[0].positions == before[0].positions);

    made.constraints = { Follow::make(HAND, BALL) };
    rig::parts(made, pose, solved(made), 0, &after);
    BOOST_REQUIRE_EQUAL(after.size(), 1U);
    checkNear((after[0].positions[0] + after[0].positions[2]) * 0.5F, glm::vec2(-4.0F, 6.0F));

    const rig::Outline spot = rig::outline(made, pose, solved(made), 0, 1).value_or(rig::Outline{});
    BOOST_REQUIRE_EQUAL(spot.positions.size(), 1U);
    checkNear(spot.positions[0], glm::vec2(-4.0F, 6.0F));
}

BOOST_AUTO_TEST_CASE(a_solved_pose_of_another_rig_is_refused) {
    const rig::Rig made = figure();
    std::vector<rig::Part> out;
    BOOST_CHECK_THROW(rig::parts(made, rig::rest(made), rig::Solved(), 0, &out), std::invalid_argument);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
