/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Lists.h>

#include <cstddef>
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
using v3d::brep::weight::tests::graded;
using v3d::brep::weight::tests::refusal;
using v3d::brep::weight::tests::strip;

/**
 * Why a mesh is not sound once one vertex's list is replaced.
 **/
std::string without(const Influences& list) {
    BRep mesh;
    strip(&mesh, graded());
    mesh.attributes().values<Influences>(Attributes::WEIGHTS)->at(2) = list;
    return refusal(mesh.validate());
}

BOOST_AUTO_TEST_CASE(weights_normalized_test) {
    BOOST_CHECK((v3d::brep::weight::normalized({ { 1, 0.5F }, { 4, 0.25F }, { 5, 0.25F } }) == Influences{ { 1, 0.5F }, { 4, 0.25F }, { 5, 0.25F } }));
    BOOST_CHECK((v3d::brep::weight::normalized({ { 1, 0.25F }, { 4, 0.125F }, { 5, 0.125F } }) == Influences{ { 1, 0.5F }, { 4, 0.25F }, { 5, 0.25F } }));

    // a point in one group follows it wholly, and one in none stays in none
    BOOST_CHECK((v3d::brep::weight::normalized({ { 3, 0.1F } }) == Influences{ { 3, 1.0F } }));
    BOOST_CHECK(v3d::brep::weight::normalized({}).empty());
}

BOOST_AUTO_TEST_CASE(weights_largest_test) {
    const Influences held{ { 0, 0.1F }, { 2, 0.3F }, { 3, 0.1F }, { 7, 0.4F }, { 8, 0.1F } };

    // the largest stay with their weights, in group order, and the earlier group wins a tie
    BOOST_CHECK((v3d::brep::weight::largest(held, 2) == Influences{ { 2, 0.3F }, { 7, 0.4F } }));
    BOOST_CHECK((v3d::brep::weight::largest(held, 4) == Influences{ { 0, 0.1F }, { 2, 0.3F }, { 3, 0.1F }, { 7, 0.4F } }));
    BOOST_CHECK((v3d::brep::weight::largest(held, 5) == held));
    BOOST_CHECK(v3d::brep::weight::largest(held, 0).empty());
}

BOOST_AUTO_TEST_CASE(weights_mixed_test) {
    const std::vector<Influences> held{ { { 0, 1.0F } }, { { 0, 0.5F }, { 2, 0.5F } }, {}, { { 1, 1.0F } } };

    // the new point is in every group its sources are in, and a source not in one counts as 0
    BOOST_CHECK((v3d::brep::weight::mixed(held, { { 1, 0.5F }, { 3, 0.5F } }) == Influences{ { 0, 0.25F }, { 1, 0.5F }, { 2, 0.25F } }));
    BOOST_CHECK((v3d::brep::weight::mixed(held, { { 0, 0.5F }, { 2, 0.5F } }) == Influences{ { 0, 0.5F } }));

    // a source with no share gives nothing, and shares that sum above one give at most 1
    BOOST_CHECK((v3d::brep::weight::mixed(held, { { 0, 1.0F }, { 3, 0.0F } }) == Influences{ { 0, 1.0F } }));
    BOOST_CHECK((v3d::brep::weight::mixed(held, { { 0, 1.0F }, { 1, 1.0F } }) == Influences{ { 0, 1.0F }, { 2, 0.5F } }));
    BOOST_CHECK(v3d::brep::weight::mixed(held, {}).empty());
}

BOOST_AUTO_TEST_CASE(weights_validate_test) {
    BOOST_CHECK_EQUAL(without({}), "");
    BOOST_CHECK_EQUAL(without({ { 0, 0.5F }, { 2, 1.0F } }), "");
    BOOST_CHECK_EQUAL(without({ { 2, 0.5F }, { 0, 0.5F } }), "the weight groups of vertex 2 are not in order, each once");
    BOOST_CHECK_EQUAL(without({ { 1, 0.5F }, { 1, 0.5F } }), "the weight groups of vertex 2 are not in order, each once");
    BOOST_CHECK_EQUAL(without({ { 1, 0.0F } }), "a weight of vertex 2 is not above 0 and at most 1");
    BOOST_CHECK_EQUAL(without({ { 1, 1.5F } }), "a weight of vertex 2 is not above 0 and at most 1");
    BOOST_CHECK_EQUAL(without({ { 1, 0.5F }, { 3, 0.5F } }), "vertex 2 is in weight group 3, which the mesh does not hold");

    // a group's name is there and is its own
    BRep mesh;
    strip(&mesh, graded());
    mesh.groups()[1] = "arm";
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "two weight groups are named arm");
    mesh.groups()[1] = "";
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "a weight group has no name");
}

BOOST_AUTO_TEST_CASE(weights_are_one_attribute_on_points_test) {
    const std::string reason = "a mesh has one attribute of weights, on its points and named weights";
    Attributes attributes;
    BOOST_CHECK_EQUAL(refusal(attributes.add("other", Domain::Point, Type::Weights, 2)), reason);
    BOOST_CHECK_EQUAL(refusal(attributes.add(Attributes::WEIGHTS, Domain::Corner, Type::Weights, 2)), reason);
    BOOST_REQUIRE(attributes.add(Attributes::WEIGHTS, Domain::Point, Type::Weights, 2).has_value());
    BOOST_CHECK_EQUAL(attributes.find(Attributes::WEIGHTS)->size(), 2U);

    Attributes::Counts counts{};
    counts[static_cast<std::size_t>(Domain::Point)] = 2;
    BOOST_CHECK_EQUAL(refusal(attributes.validate(counts)), "");
    attributes.find(Attributes::WEIGHTS)->name = "other";
    BOOST_CHECK_EQUAL(refusal(attributes.validate(counts)), reason);
}

};  // namespace
