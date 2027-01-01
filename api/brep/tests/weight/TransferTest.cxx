/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Transfer.h>
#include <api/brep/weight/Within.h>
#include <api/type/geometry/Plane.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "Weighted.h"

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace weight = v3d::brep::weight;

using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::type::geometry::Plane;
using weight::tests::graded;
using weight::tests::holds;
using weight::tests::refusal;
using weight::tests::strip;

constexpr glm::mat4 SAME(1.0F);

/**
 * A mesh of loose vertices, with no group.
 **/
void loose(BRep* mesh, const std::vector<glm::vec3>& points) {
    for (const glm::vec3& point : points) {
        mesh->addVertex(v3d::brep::Vertex(point));
    }
}

/**
 * A ball of radius 1, of 16 bands of 24 flat faces.
 **/
boost::shared_ptr<BRep> ball() {
    constexpr int BANDS = 16;
    constexpr int SIDES = 24;
    const auto at = [](int band, int side) {
        const float down = glm::pi<float>() * static_cast<float>(band) / static_cast<float>(BANDS);
        const float around = 2.0F * glm::pi<float>() * static_cast<float>(side % SIDES) / static_cast<float>(SIDES);
        const float radius = band % BANDS == 0 ? 0.0F : std::sin(down);
        return glm::vec3(radius * std::cos(around), radius * std::sin(around), std::cos(down));
    };
    std::vector<std::vector<glm::vec3>> loops;
    for (int band = 0; band < BANDS; band++) {
        for (int side = 0; side < SIDES; side++) {
            loops.push_back({ at(band, side), at(band, side + 1), at(band + 1, side + 1), at(band + 1, side) });
        }
    }
    const auto made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(loops), v3d::brep::build::Options{});
    BOOST_REQUIRE(made.has_value());
    return made->mesh;
}

BOOST_AUTO_TEST_CASE(weights_transfer_test) {
    BRep source;
    strip(&source, graded());
    BRep mesh;
    loose(&mesh, { { 1.0F, 1.0F, 0.0F }, { 1.5F, 0.0F, 2.0F }, { -3.0F, -1.0F, 0.0F }, { 9.0F, 9.0F, 9.0F } });
    BOOST_REQUIRE_EQUAL(weight::addGroup(mesh, "tip").value_or(9), 0U);
    BOOST_CHECK(weight::transfer(mesh, { 0, 1, 2 }, source, SAME, {}).value_or(false));

    // groups match by name, and those the mesh does not have are added after its own
    BOOST_CHECK((mesh.groups() == std::vector<std::string>{ "tip", "arm", "hand" }));
    BOOST_CHECK(holds(mesh, 0, { { 1, 0.75F }, { 2, 0.25F } }));

    // a point beside an edge takes a mix of its ends, and one past a corner takes the corner's
    BOOST_CHECK(holds(mesh, 1, { { 0, 0.5F }, { 1, 0.25F }, { 2, 0.25F } }));
    BOOST_CHECK(holds(mesh, 2, { { 1, 1.0F } }));
    BOOST_CHECK(holds(mesh, 3, {}));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");
    BOOST_CHECK(!weight::transfer(mesh, { 0, 1, 2 }, source, SAME, {}).value_or(true));
}

BOOST_AUTO_TEST_CASE(weights_transfer_locked_and_placed_test) {
    BRep source;
    strip(&source, graded());
    BRep mesh;
    loose(&mesh, { { 10.0F, 0.0F, 0.0F }, { 12.0F, 0.0F, 0.0F } });
    for (const char* const name : { "arm", "ear" }) {
        BOOST_REQUIRE(weight::addGroup(mesh, name).has_value());
    }
    BOOST_REQUIRE(weight::set(mesh, { 0, 1 }, 0, 0.5F, {}).has_value());
    BOOST_REQUIRE(weight::set(mesh, { 0, 1 }, 1, 0.5F, {}).has_value());

    // the mesh stands 10 along x from the source. A locked group keeps its weights, and a point
    // leaves an unlocked one the source does not have
    const glm::mat4 placed = glm::translate(SAME, glm::vec3(-10.0F, 0.0F, 0.0F));
    BOOST_CHECK(weight::transfer(mesh, { 0, 1 }, source, placed, { 0 }).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.5F } }));
    BOOST_CHECK(holds(mesh, 1, { { 0, 0.5F }, { 3, 1.0F } }));

    // NOLINTNEXTLINE(readability-suspicious-call-argument) - the mesh with no face is the one read
    BOOST_CHECK_EQUAL(refusal(weight::transfer(source, { 0 }, mesh, SAME, {})), "the other mesh has no face to take weights from");
    BOOST_CHECK_EQUAL(refusal(weight::transfer(mesh, { 2 }, source, SAME, {})), "the mesh has no vertex 2");
}

BOOST_AUTO_TEST_CASE(weights_transfer_within_one_mesh_test) {
    // every point's place is read before any changes, so a mesh can be moved along itself
    BRep mesh;
    strip(&mesh, graded());
    BOOST_CHECK(weight::transfer(mesh, { 0, 3 }, mesh, glm::translate(SAME, glm::vec3(1.0F, 0.0F, 0.0F)), {}).value_or(false));
    BOOST_CHECK(holds(mesh, 0, graded()[3]));
    BOOST_CHECK(holds(mesh, 3, graded()[5]));
}

BOOST_AUTO_TEST_CASE(weights_mirror_test) {
    // the plane x = 1, given with a normal that is not a unit vector, swaps the strip's ends
    Plane plane;
    plane.calculate(glm::vec3(4.0F, 0.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F));
    BRep mesh;
    strip(&mesh, graded());
    BOOST_CHECK(weight::mirror(mesh, { 2, 3, 4, 5 }, 0, 2, plane, {}).value_or(false));

    // tip becomes the image of arm at those points, and no other group's weights change
    BOOST_CHECK(holds(mesh, 4, { { 1, 0.5F }, { 2, 1.0F } }));
    BOOST_CHECK(holds(mesh, 5, { { 2, 1.0F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 0.5F }, { 2, 0.5F } }));
    BOOST_CHECK(holds(mesh, 0, graded()[0]));

    // one group for both gives one side the other's weights, and an image of 0 takes a point out
    strip(&mesh, graded());
    BOOST_CHECK(weight::mirror(mesh, { 0, 5 }, 2, 2, plane, {}).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 1.0F }, { 2, 1.0F } }));
    BOOST_CHECK(holds(mesh, 5, {}));

    BOOST_CHECK_EQUAL(refusal(weight::mirror(mesh, { 0 }, 0, 2, plane, { 2 })), "weight group tip is locked");
    BOOST_CHECK_EQUAL(refusal(weight::mirror(mesh, { 0 }, 4, 2, plane, {})), "the mesh has no weight group 4");
    BOOST_CHECK_EQUAL(refusal(weight::mirror(mesh, { 0 }, 0, 2, Plane(), {})), "the mirror plane has no normal");
}

BOOST_AUTO_TEST_CASE(weights_transfer_finds_the_nearest_place_test) {
    // each vertex of the ball holds its own position in three groups, so what a point is given says
    // which place its weights came from
    const boost::shared_ptr<BRep> from = ball();
    for (const char* const name : { "x", "y", "z" }) {
        BOOST_REQUIRE(weight::addGroup(*from, name).has_value());
    }
    for (Index vertex = 0; vertex < from->vertexCount(); vertex++) {
        const glm::vec3 position = from->vertex(vertex)->point();
        for (Index axis = 0; axis < 3; axis++) {
            BOOST_REQUIRE(weight::set(*from, { vertex }, axis, (position[static_cast<glm::length_t>(axis)] + 1.0F) / 2.0F, {}).has_value());
        }
    }
    std::vector<glm::vec3> points;
    std::vector<Index> every;
    for (Index at = 0; at < 200; at++) {
        points.emplace_back((static_cast<float>(at % 7) * 0.5F) - 1.5F, (static_cast<float>(at % 11) * 0.3F) - 1.5F, (static_cast<float>(at % 13) * 0.25F) - 1.5F);
        every.push_back(at);
    }
    BRep mesh;
    loose(&mesh, points);
    BOOST_REQUIRE(weight::transfer(mesh, every, *from, SAME, {}).has_value());

    // the ball lies within the sphere, by no more than its flat faces cut into it
    for (const Index at : every) {
        const glm::vec3 place = (glm::vec3(weight::weightOf(mesh, at, 0), weight::weightOf(mesh, at, 1), weight::weightOf(mesh, at, 2)) * 2.0F) - 1.0F;
        const float round = std::abs(glm::length(points[at]) - 1.0F);
        BOOST_CHECK_SMALL(glm::distance(points[at], place) - round, 0.03F);
    }

    // a point at a vertex takes that vertex's weights and no other's
    BRep same;
    loose(&same, { from->vertex(40)->point() });
    BOOST_REQUIRE(weight::transfer(same, { 0 }, *from, SAME, {}).has_value());
    const std::vector<weight::Influences>& given = *same.attributes().values<weight::Influences>(Attributes::WEIGHTS);
    BOOST_CHECK((given[0] == from->attributes().values<weight::Influences>(Attributes::WEIGHTS)->at(40)));
}

BOOST_AUTO_TEST_CASE(weights_transfer_within_test) {
    BRep source;
    strip(&source, graded());
    // the points are 10 along x from the source. They are at a corner of it, halfway along its
    // lower side, inside it, past its end by 0.05 and by 0.5, and beside its lower side by 0.05
    BRep mesh;
    loose(&mesh, { { 12.0F, 1.0F, 0.0F }, { 10.5F, 0.0F, 0.0F }, { 11.5F, 0.5F, 0.0F }, { 12.05F, 0.0F, 0.0F }, { 12.5F, 0.0F, 0.0F }, { 10.5F, -0.05F, 0.0F } });
    for (const char* const name : { "end", "none", "upper", "lower" }) {
        BOOST_REQUIRE(weight::addGroup(mesh, name).has_value());
    }
    const std::vector<Index> every{ 0, 1, 2, 3, 4, 5 };
    BOOST_REQUIRE(weight::set(mesh, every, 1, 0.5F, {}).has_value());
    const weight::Within within{ .toSource = glm::translate(SAME, glm::vec3(-10.0F, 0.0F, 0.0F)), .distance = 0.1F,
        .groups = { { .own = 3, .other = 1 }, { .own = 2, .other = 0 }, { .own = 0, .other = 2 } } };
    const auto taken = weight::transferWithin(mesh, every, source, within, {});
    BOOST_REQUIRE_EQUAL(refusal(taken), "");

    // the groups match by the pairs alone, and a point leaves the group that is in none
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.5F }, { 3, 0.5F } }));
    BOOST_CHECK(holds(mesh, 1, { { 2, 0.75F }, { 3, 0.25F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 1.0F } }));
    BOOST_CHECK(holds(mesh, 5, { { 2, 0.75F }, { 3, 0.25F } }));
    BOOST_CHECK_EQUAL(mesh.groups().size(), 4U);

    // a point past the distance keeps its weights. One halfway along a side has no partner, and
    // neither one inside the source nor one beside it is on its outline
    BOOST_CHECK(holds(mesh, 4, { { 1, 0.5F } }));
    BOOST_CHECK(taken->held == (std::vector<Index>{ 0, 1, 2, 3, 5 }));
    BOOST_CHECK(taken->changed == taken->held);
    BOOST_CHECK(taken->unpaired == std::vector<Index>{ 1 });

    // taken again, the same points are held and none changes
    const std::uint64_t changes = mesh.changes();
    const auto again = weight::transferWithin(mesh, every, source, within, {});
    BOOST_REQUIRE(again.has_value());
    BOOST_CHECK(again->held == taken->held);
    BOOST_CHECK(again->changed.empty());
    BOOST_CHECK(again->unpaired == taken->unpaired);
    BOOST_CHECK_EQUAL(mesh.changes(), changes);
}

BOOST_AUTO_TEST_CASE(weights_transfer_within_equal_test) {
    // points of a mesh that is turned and far from the origin, so none is quite where its partner
    // is. Points in one place have equal lists even at a distance of 0
    BRep source;
    strip(&source, graded());
    const glm::mat4 toSource = glm::rotate(glm::translate(SAME, glm::vec3(1.0F, 1.0F, 0.0F)), 0.7F, glm::vec3(0.0F, 0.0F, 1.0F)) *
        glm::translate(SAME, glm::vec3(-30.0F, -40.0F, 0.0F));
    const glm::mat4 fromSource = glm::inverse(toSource);
    BRep mesh;
    loose(&mesh, { glm::vec3(fromSource * glm::vec4(2.0F, 1.0F, 0.0F, 1.0F)), glm::vec3(fromSource * glm::vec4(1.0F, 1.0F, 0.0F, 1.0F)),
        glm::vec3(fromSource * glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)), glm::vec3(fromSource * glm::vec4(1.5F, 1.0F, 0.0F, 1.0F)) });
    for (const char* const name : { "arm", "hand", "tip" }) {
        BOOST_REQUIRE(weight::addGroup(mesh, name).has_value());
    }
    const auto taken = weight::transferWithin(mesh, { 0, 1, 2, 3 }, source,
        { .toSource = toSource, .groups = { { .own = 0, .other = 0 }, { .own = 1, .other = 1 }, { .own = 2, .other = 2 } } }, {});
    BOOST_REQUIRE_EQUAL(refusal(taken), "");
    BOOST_CHECK(taken->held == (std::vector<Index>{ 0, 1, 2, 3 }));
    const std::vector<weight::Influences>& given = *mesh.attributes().values<weight::Influences>(Attributes::WEIGHTS);
    BOOST_CHECK((given[0] == graded()[4]));
    BOOST_CHECK((given[1] == graded()[2]));
    BOOST_CHECK((given[2] == graded()[3]));
    BOOST_CHECK(taken->unpaired == std::vector<Index>{ 3 });
}

BOOST_AUTO_TEST_CASE(weights_transfer_within_locked_and_summed_test) {
    BRep source;
    strip(&source, { { { 0, 0.5F }, { 1, 0.25F }, { 2, 0.25F } }, { { 0, 1.0F }, { 1, 1.0F }, { 2, 0.5F } }, {}, {}, {}, { { 0, 1.0F } } });
    BRep mesh;
    loose(&mesh, { { 0.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 2.0F, 0.0F, 0.0F } });
    for (const char* const name : { "both", "other", "kept" }) {
        BOOST_REQUIRE(weight::addGroup(mesh, name).has_value());
    }
    BOOST_REQUIRE(weight::set(mesh, { 0, 1, 2 }, 2, 0.5F, {}).has_value());

    // two groups give to one, which has their sum. A sum above 1 is brought to 1 with the point's
    // other weights in proportion, and a locked group keeps its weight
    const std::vector<weight::Within::Pair> pairs{ { .own = 0, .other = 0 }, { .own = 0, .other = 1 }, { .own = 1, .other = 2 } };
    BOOST_REQUIRE_EQUAL(refusal(weight::transferWithin(mesh, { 0, 1, 2 }, source, { .groups = pairs }, { 2 })), "");
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.75F }, { 1, 0.25F }, { 2, 0.5F } }));
    BOOST_CHECK(holds(mesh, 1, { { 0, 1.0F }, { 1, 0.25F }, { 2, 0.5F } }));
    BOOST_REQUIRE_EQUAL(refusal(weight::transferWithin(mesh, { 0, 2 }, source, { .groups = pairs }, { 0 })), "");
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.75F }, { 1, 0.25F } }));

    // the weights of a group in no pair are not taken
    BOOST_REQUIRE_EQUAL(refusal(weight::transferWithin(mesh, { 0 }, source, { .groups = { { .own = 1, .other = 1 } } }, {})), "");
    BOOST_CHECK(holds(mesh, 0, { { 1, 0.25F } }));
}

BOOST_AUTO_TEST_CASE(weights_transfer_within_refused_test) {
    BRep source;
    strip(&source, graded());
    BRep mesh;
    loose(&mesh, { { 0.0F, 0.0F, 0.0F } });
    BOOST_REQUIRE(weight::addGroup(mesh, "own").has_value());
    const std::uint64_t changes = mesh.changes();
    const auto refused = [&](const std::vector<Index>& points, const weight::Within& within, const std::vector<Index>& locked) {
        return refusal(weight::transferWithin(mesh, points, source, within, locked));
    };
    BOOST_CHECK_EQUAL(refused({ 1 }, {}, {}), "the mesh has no vertex 1");
    BOOST_CHECK_EQUAL(refused({ 0 }, {}, { 1 }), "the mesh has no weight group 1");
    BOOST_CHECK_EQUAL(refused({ 0 }, { .distance = -1.0F }, {}), "the distance is not a number of 0 or more");
    BOOST_CHECK_EQUAL(refused({ 0 }, { .distance = std::numeric_limits<float>::infinity() }, {}), "the distance is not a number of 0 or more");
    BOOST_CHECK_EQUAL(refused({ 0 }, { .groups = { { .own = 1, .other = 0 } } }, {}), "the mesh has no weight group 1");
    BOOST_CHECK_EQUAL(refused({ 0 }, { .groups = { { .own = 0, .other = 3 } } }, {}), "the other mesh has no weight group 3");
    BOOST_CHECK_EQUAL(refused({ 0 }, { .groups = { { .own = 0, .other = 1 }, { .own = 0, .other = 1 } } }, {}),
        "weight group hand of the other mesh is in two pairs");
    BOOST_CHECK_EQUAL(mesh.changes(), changes);

    // NOLINTNEXTLINE(readability-suspicious-call-argument) - the mesh with no face is the one read
    BOOST_CHECK_EQUAL(refusal(weight::transferWithin(source, { 0 }, mesh, {}, {})), "the other mesh has no face to take weights from");
}

};  // namespace
