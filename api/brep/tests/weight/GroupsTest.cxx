/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Weighted.h"

#include <boost/test/unit_test.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Domain;
using v3d::brep::Type;
using v3d::brep::weight::Influences;
using v3d::brep::weight::oppositeOf;
using v3d::brep::weight::tests::graded;
using v3d::brep::weight::tests::holds;
using v3d::brep::weight::tests::refusal;
using v3d::brep::weight::tests::strip;

BOOST_AUTO_TEST_CASE(weight_groups_add_and_rename_test) {
    BRep mesh;
    strip(&mesh, graded());
    const Attributes weights = mesh.attributes();
    const std::uint64_t changes = mesh.changes();

    // a new group is last, has no point, and changes no point's list
    BOOST_CHECK_EQUAL(v3d::brep::weight::addGroup(mesh, "tail").value_or(0), 3U);
    BOOST_CHECK(mesh.changes() > changes);
    BOOST_CHECK((mesh.attributes() == weights));
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::addGroup(mesh, "hand")), "the mesh already has a weight group hand");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::addGroup(mesh, "")), "a weight group needs a name");

    // neither does a new name
    BOOST_CHECK(v3d::brep::weight::renameGroup(mesh, 1, "paw").has_value());
    BOOST_CHECK((mesh.groups() == std::vector<std::string>{ "arm", "paw", "tip", "tail" }));
    BOOST_CHECK((mesh.attributes() == weights));
    BOOST_CHECK(v3d::brep::weight::renameGroup(mesh, 1, "paw").has_value());
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::renameGroup(mesh, 1, "tip")), "the mesh already has a weight group tip");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::renameGroup(mesh, 4, "ear")), "the mesh has no weight group 4");
    BOOST_CHECK(v3d::brep::weight::groupNamed(mesh, "tip") == std::optional<v3d::brep::Index>(2));
    BOOST_CHECK(!v3d::brep::weight::groupNamed(mesh, "hand").has_value());

    // a group may share its name with a material slot
    mesh.slots().emplace_back("arm");
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");
}

BOOST_AUTO_TEST_CASE(weight_groups_reorder_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_REQUIRE(v3d::brep::weight::reorderGroups(mesh, { 2, 0, 1 }).has_value());

    // each point stays in its groups, listed in the new order
    BOOST_CHECK((mesh.groups() == std::vector<std::string>{ "tip", "arm", "hand" }));
    BOOST_CHECK(holds(mesh, 0, { { 1, 1.0F } }));
    BOOST_CHECK(holds(mesh, 2, { { 1, 0.75F }, { 2, 0.25F } }));
    BOOST_CHECK(holds(mesh, 4, { { 0, 0.5F }, { 2, 0.5F } }));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");

    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::reorderGroups(mesh, { 0, 1 })), "the order has 2 weight groups, and the mesh has 3");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::reorderGroups(mesh, { 0, 1, 1 })), "the order names weight group arm twice");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::reorderGroups(mesh, { 0, 1, 3 })), "the mesh has no weight group 3");
    BOOST_CHECK((mesh.groups() == std::vector<std::string>{ "tip", "arm", "hand" }));
}

BOOST_AUTO_TEST_CASE(weight_groups_remove_test) {
    BRep mesh;
    strip(&mesh, graded());
    BOOST_REQUIRE(v3d::brep::weight::removeGroup(mesh, 1).has_value());

    // its points leave it with their other weights unchanged, and the group after it moves down
    BOOST_CHECK((mesh.groups() == std::vector<std::string>{ "arm", "tip" }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F } }));
    BOOST_CHECK(holds(mesh, 4, { { 1, 0.5F } }));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::removeGroup(mesh, 2)), "the mesh has no weight group 2");

    // the attribute goes with the last group
    BOOST_REQUIRE(v3d::brep::weight::removeGroup(mesh, 0).has_value());
    BOOST_CHECK(mesh.attributes().find(Attributes::WEIGHTS) != nullptr);
    BOOST_REQUIRE(v3d::brep::weight::removeGroup(mesh, 0).has_value());
    BOOST_CHECK(mesh.attributes().find(Attributes::WEIGHTS) == nullptr);

    // an attribute of the name that holds something else is not renumbered
    BOOST_REQUIRE(v3d::brep::weight::addGroup(mesh, "arm").has_value());
    BOOST_REQUIRE(mesh.attributes().add(Attributes::WEIGHTS, Domain::Point, Type::Float, mesh.vertexCount()).has_value());
    BOOST_CHECK_EQUAL(refusal(v3d::brep::weight::removeGroup(mesh, 0)), "the mesh's weights attribute is of another type");
    BOOST_CHECK_EQUAL(mesh.groups().size(), 1U);
}

BOOST_AUTO_TEST_CASE(weight_opposite_name_test) {
    const std::vector<std::vector<std::string>> pairs{ { "arm.L", "arm.R" }, { "arm_l", "arm_r" }, { "L_arm_JNT", "R_arm_JNT" }, { "LeftFoot", "RightFoot" },
        { "mixamorig:LeftUpLeg", "mixamorig:RightUpLeg" }, { "footLeft", "footRight" }, { "left hand.001", "right hand.001" }, { "LEFT_EYE", "RIGHT_EYE" },
        { "armL", "armR" }, { "hand1.L.002", "hand1.R.002" } };
    for (const std::vector<std::string>& pair : pairs) {
        BOOST_CHECK_EQUAL(oppositeOf(pair[0]).value_or("none"), pair[1]);
        BOOST_CHECK_EQUAL(oppositeOf(pair[1]).value_or("none"), pair[0]);
    }

    // a side is a whole word, and a letter before a number is not one
    for (const char* const name : { "", "spine", "upright", "leftover", "L4", "Rib", "..." }) {
        BOOST_CHECK(!oppositeOf(name).has_value());
    }
}

};  // namespace
