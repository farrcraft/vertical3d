/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/tests/control/rig/Pane.h>
#include <vertical3d/tests/support/Limb.h>

#include <sstream>
#include <string>

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::item::Joint;

/**
 * A posed arm, with the elbow selected.
 **/
struct Bench : v3d::editor::test::Pane {
    Bench() :
        Pane("v3d_joint_rows"),
        limb(document->scene()) {
        look = [this]() {
            const Joint& joint = *limb.elbow;
            std::ostringstream made;
            made << joint.rest().position.x << " " << joint.rest().position.y << " " << joint.rest().position.z << " turned " << joint.rest().rotation.w << " "
                 << joint.rest().rotation.x << " " << joint.rest().rotation.y << " " << joint.rest().rotation.z << " by " << joint.rest().scale.x << " "
                 << joint.rest().scale.y << " " << joint.rest().scale.z << " " << joint.length() << " along " << v3d::editor::scene::item::name(joint.axis());
            return made.str();
        };
        select("elbow.L");
    }

    v3d::editor::test::Limb limb;
};

BOOST_AUTO_TEST_SUITE(joint_rows_test)

/**
 * Each number of a joint's rest is dragged as one change. The joint's own numbers stay.
 **/
BOOST_FIXTURE_TEST_CASE(a_rest_is_dragged, Bench) {
    const glm::vec3 scaled = limb.elbow->scale();
    one("edit rest", [this]() { drag(at("X", "Rest Translation"), { 10.0F, 30.0F }); });
    BOOST_CHECK_GT(limb.elbow->rest().position.x, 2.0F);
    BOOST_CHECK_EQUAL(limb.elbow->rest().position.y, 0.0F);
    one("edit rest", [this]() { drag(at("Z", "Rest Rotation"), { 10.0F, 30.0F }); });
    BOOST_CHECK_GT(limb.elbow->rest().rotation.z, 0.0F);
    BOOST_CHECK_SMALL(limb.elbow->rest().rotation.x, 1e-5F);
    one("edit rest", [this]() { drag(at("Y", "Rest Scale"), { 10.0F, 30.0F }); });
    BOOST_CHECK_GT(limb.elbow->rest().scale.y, 1.0F);
    BOOST_CHECK(limb.elbow->scale() == scaled);
    BOOST_REQUIRE(!said.empty());
    BOOST_CHECK_EQUAL(said.back(), "edited the rest of elbow.L");
}

/**
 * A length is one change of the length command, and is never less than nothing. An axis is chosen
 * from a list and turns nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_bone_is_changed, Bench) {
    one("length", [this]() { drag(at("Length", "Bone"), { 10.0F, 30.0F }); });
    BOOST_CHECK_GT(limb.elbow->length(), 2.0F);
    const glm::vec3 wrist = limb.at(*limb.wrist);
    one("edit axis", [this]() { pick(at("Axis", "Bone"), "-Y"); });
    BOOST_CHECK(limb.elbow->axis() == Joint::Axis::MinusY);
    BOOST_CHECK(limb.at(*limb.wrist) == wrist);
    drag(at("Length", "Bone"), { -4000.0F });
    BOOST_CHECK_GE(limb.elbow->length(), 0.0F);
}

/**
 * The rows are a joint's alone.
 **/
BOOST_FIXTURE_TEST_CASE(other_items_have_no_rest, Bench) {
    BOOST_CHECK(wrote("Rest Translation"));
    select("Sleeve");
    BOOST_CHECK(!wrote("Rest Translation"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
