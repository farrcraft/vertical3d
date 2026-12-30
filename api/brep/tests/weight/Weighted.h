/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::tests {

/**
 * The reason something was refused, or nothing when it was not.
 **/
template <typename T>
std::string refusal(const std::expected<T, v3d::type::Failure>& result) {
    return result ? std::string() : result.error().reason;
}

/**
 * Whether a point is in the groups given and no other, each with its weight within float error.
 **/
inline bool holds(const BRep& mesh, Index point, const Influences& expected) {
    const std::vector<Influences>* lists = mesh.attributes().values<Influences>(Attributes::WEIGHTS);
    const Influences held = lists == nullptr ? Influences{} : lists->at(point);
    bool same = held.size() == expected.size();
    for (std::size_t entry = 0; same && entry < held.size(); entry++) {
        same = held[entry].group == expected[entry].group && std::abs(held[entry].weight - expected[entry].weight) < 1.0e-5F;
    }
    if (!same) {
        for (const Influence& influence : held) {
            BOOST_TEST_MESSAGE("vertex " << point << " is in group " << influence.group << " with " << influence.weight);
        }
    }
    return same;
}

/**
 * A strip of two unit squares along x, from (0, 0, 0) to (2, 1, 0), with groups arm, hand and tip.
 * Vertices 0, 1, 2 and 3 are the first square's from the origin round by (0, 1), (1, 1) and (1, 0).
 * Vertices 4 and 5 are (2, 1) and (2, 0).
 *
 * @param lists each vertex's groups and weights
 **/
inline void strip(BRep* mesh, const std::vector<Influences>& lists) {
    const auto made = build::mesh(build::Polygons::of({ { { 0.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 1.0F, 0.0F, 0.0F } },
        { { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 2.0F, 1.0F, 0.0F }, { 2.0F, 0.0F, 0.0F } } }), build::Options{});
    BOOST_REQUIRE(made.has_value());
    mesh->restore(made->mesh->snapshot());
    for (const char* const name : { "arm", "hand", "tip" }) {
        BOOST_REQUIRE(addGroup(*mesh, name).has_value());
    }
    const auto added = mesh->attributes().add(Attributes::WEIGHTS, Domain::Point, Type::Weights, mesh->vertexCount());
    BOOST_REQUIRE(added.has_value());
    BOOST_REQUIRE_EQUAL(lists.size(), mesh->vertexCount());
    (*added)->values = lists;
    BOOST_REQUIRE_EQUAL(refusal(mesh->validateStrict()), "");
}

/**
 * Weights for strip(): the first square's far side in arm alone, the middle in arm and hand, and
 * the end in hand and tip.
 **/
inline std::vector<Influences> graded() {
    return { { { 0, 1.0F } }, { { 0, 1.0F } }, { { 0, 0.75F }, { 1, 0.25F } }, { { 0, 0.5F }, { 1, 0.5F } }, { { 1, 0.5F }, { 2, 0.5F } }, { { 2, 1.0F } } };
}

};  // namespace v3d::brep::weight::tests
