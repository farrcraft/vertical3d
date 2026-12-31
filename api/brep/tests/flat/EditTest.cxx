/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/flat/Edit.h>

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/flat/Cut.h>
#include <api/brep/flat/Move.h>
#include <api/brep/flat/Recut.h>
#include <api/brep/flat/Shape.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <api/type/Random.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Domain;
using v3d::brep::Index;
using v3d::brep::INVALID_ID;
using v3d::brep::Type;
using v3d::brep::flat::FIXED;
using v3d::brep::flat::Recut;
using v3d::brep::flat::Shape;
using v3d::brep::weight::Influences;

using Ends = std::pair<Index, Index>;
using Edited = std::expected<Recut, v3d::type::Failure>;

constexpr const char* TARGET = "target.smile";
constexpr const char* HELD = "held shape";

Ends ends(Index first, Index second) {
    return {std::min(first, second), std::max(first, second)};
}

/** Triangles as a mesh whose points are the vertices of the same numbers. **/
BRep built(const std::vector<glm::vec2>& points, const std::vector<std::array<Index, 3>>& triangles,
    v3d::brep::build::Winding winding = v3d::brep::build::Winding::CounterClockwise) {
    v3d::brep::build::Polygons polygons;
    for (const glm::vec2& point : points) {
        polygons.points.emplace_back(point, 0.0F);
    }
    for (const std::array<Index, 3>& triangle : triangles) {
        polygons.counts.push_back(3);
        polygons.indices.insert(polygons.indices.end(), triangle.begin(), triangle.end());
    }
    v3d::brep::build::Options options;
    options.winding = winding;
    options.weld = false;
    const std::expected<v3d::brep::build::Built, v3d::type::Failure> made = v3d::brep::build::mesh(polygons, options);
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    return BRep(*made->mesh);
}

/** The numbered edge between each two points that one joins. **/
std::map<Ends, Index> edgesOf(const BRep& mesh) {
    std::map<Ends, Index> edges;
    for (Index face = 0; face < mesh.faceCount(); ++face) {
        const std::vector<Index> loop = v3d::brep::faceLoop(mesh, face);
        Index from = mesh.edge(loop.back())->vertex();
        for (const Index half : loop) {
            edges[ends(from, mesh.edge(half)->vertex())] = mesh.edge(half)->fullEdge();
            from = mesh.edge(half)->vertex();
        }
    }
    return edges;
}

/** The ends of each fixed edge. **/
std::set<Ends> fixedOf(const BRep& mesh) {
    std::set<Ends> fixed;
    const std::vector<bool>* const marks = mesh.attributes().values<bool>(FIXED);
    for (const auto& [joined, edge] : edgesOf(mesh)) {
        if (marks != nullptr && (*marks)[edge]) {
            fixed.insert(joined);
        }
    }
    return fixed;
}

/** The ends of each edge with one face. **/
std::set<Ends> outlineOf(const BRep& mesh) {
    std::map<Index, int> sides;
    for (Index half = 0; half < mesh.edgeCount(); ++half) {
        ++sides[mesh.edge(half)->fullEdge()];
    }
    std::set<Ends> outline;
    for (const auto& [joined, edge] : edgesOf(mesh)) {
        if (sides[edge] == 1) {
            outline.insert(joined);
        }
    }
    return outline;
}

/** The area of each face, above 0 where it faces up z. **/
std::vector<double> areasOf(const BRep& mesh) {
    std::vector<double> areas;
    for (Index face = 0; face < mesh.faceCount(); ++face) {
        double sum = 0.0;
        const std::vector<Index> loop = v3d::brep::faceLoop(mesh, face);
        glm::dvec2 from(mesh.vertex(mesh.edge(loop.back())->vertex())->point());
        for (const Index half : loop) {
            const glm::dvec2 to(mesh.vertex(mesh.edge(half)->vertex())->point());
            // a face's loop runs clockwise seen from the side it faces
            sum -= ((from.x * to.y) - (to.x * from.y)) / 2.0;
            from = to;
        }
        areas.push_back(sum);
    }
    return areas;
}

double areaOf(const BRep& mesh) {
    double sum = 0.0;
    for (const double area : areasOf(mesh)) {
        sum += area;
    }
    return sum;
}

template <typename T>
void put(BRep* mesh, std::string_view name, Domain domain, Type type, const std::vector<T>& values) {
    const std::size_t count = mesh->counts()[static_cast<std::size_t>(domain)];
    BOOST_REQUIRE(values.size() == count);
    const auto layer = mesh->attributes().add(name, domain, type, count);
    BOOST_REQUIRE(layer.has_value());
    (*layer)->values = values;
}

glm::vec2 uvAt(const glm::vec2& place) {
    return {0.1F + (place.x * 0.05F), 0.9F - (place.y * 0.04F)};
}

/**
 * Give a mesh UVs that run evenly across it, and weights, a target and a held shape that follow no
 * pattern from one point to the next.
 **/
void dress(BRep* mesh) {
    v3d::type::Random random(7);
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh, "upper").has_value());
    BOOST_REQUIRE(v3d::brep::weight::addGroup(*mesh, "lower").has_value());
    std::vector<Influences> weights;
    std::vector<glm::vec3> target;
    std::vector<glm::vec3> held;
    for (Index vertex = 0; vertex < mesh->vertexCount(); ++vertex) {
        const float share = static_cast<float>(1 + random.below(98)) / 99.0F;
        weights.push_back({{.group = 0, .weight = share}, {.group = 1, .weight = 1.0F - share}});
        target.emplace_back(static_cast<float>(random.below(100)) / 7.0F, static_cast<float>(random.below(100)) / 7.0F, 0.0F);
        held.emplace_back(static_cast<float>(random.below(100)) / 3.0F, static_cast<float>(random.below(100)) / 3.0F, 0.0F);
    }
    put(mesh, Attributes::WEIGHTS, Domain::Point, Type::Weights, weights);
    put(mesh, TARGET, Domain::Point, Type::Float3, target);
    put(mesh, HELD, Domain::Point, Type::Float3, held);
    std::vector<glm::vec2> uvs;
    uvs.reserve(mesh->edgeCount());
    for (Index half = 0; half < mesh->edgeCount(); ++half) {
        uvs.push_back(uvAt(glm::vec2(mesh->vertex(mesh->edge(half)->vertex())->point())));
    }
    put(mesh, Attributes::UV, Domain::Corner, Type::Uv, uvs);
    BOOST_REQUIRE(mesh->validateStrict().has_value());
}

/** A shape cut into a mesh, with its fixed edges marked and values on its points. **/
BRep meshOf(const Shape& shape) {
    const auto cut = v3d::brep::flat::cut(shape);
    BOOST_REQUIRE_MESSAGE(cut.has_value(), (cut ? std::string() : cut.error().reason));
    BRep mesh = built(cut->points, cut->triangles);
    dress(&mesh);
    if (!cut->edges.empty()) {
        BOOST_REQUIRE(v3d::brep::flat::fixEdges(mesh, cut->edges).has_value());
    }
    return mesh;
}

/** A square of a size with its lowest corner at a place. **/
std::vector<glm::vec2> squareAt(const glm::vec2& corner, float size) {
    return {corner, corner + glm::vec2(size, 0.0F), corner + glm::vec2(size, size), corner + glm::vec2(0.0F, size)};
}

/** A 10 by 10 square, points 0 to 3, with points 4 at (3, 5) and 5 at (7, 5) inside. **/
Shape sleeve() {
    Shape shape = Shape::of({squareAt({0.0F, 0.0F}, 10.0F)});
    shape.points.emplace_back(3.0F, 5.0F);
    shape.points.emplace_back(7.0F, 5.0F);
    return shape;
}

/** A 10 by 10 square, points 0 to 3, with a hole of points 4 to 7 from (4, 4) to (6, 6). **/
Shape holed() {
    return Shape::of({squareAt({0.0F, 0.0F}, 10.0F), squareAt({4.0F, 4.0F}, 2.0F)});
}

/** The UV of a point, from every corner at it. **/
glm::vec2 uvOf(const BRep& mesh, Index vertex) {
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>(Attributes::UV);
    std::optional<glm::vec2> found;
    for (Index half = 0; half < mesh.edgeCount(); ++half) {
        if (mesh.edge(half)->vertex() == vertex) {
            BOOST_TEST((!found || *found == uvs[half]));
            found = uvs[half];
        }
    }
    BOOST_REQUIRE(found.has_value());
    return *found;
}

/** The value of an attribute on points at one of them. **/
template <typename T>
T valueOf(const BRep& mesh, std::string_view name, Index vertex) {
    return mesh.attributes().values<T>(name)->at(vertex);
}

/**
 * Check that a mesh is sound, faces up z and does not fold, and that each point that stayed has the
 * values it had.
 **/
void checkKept(const BRep& before, const BRep& after, const Recut& edit) {
    const auto sound = after.validateStrict();
    BOOST_REQUIRE_MESSAGE(sound.has_value(), (sound ? std::string() : sound.error().reason));
    const std::vector<double> areas = areasOf(after);
    BOOST_TEST(std::ranges::all_of(areas, [](double area) { return area > 0.0; }));
    for (Index face = 0; face < after.faceCount(); ++face) {
        BOOST_TEST(after.face(face)->normal().z > 0.999F);
    }
    BOOST_TEST(after.slots() == before.slots());
    BOOST_TEST(after.groups() == before.groups());

    BOOST_REQUIRE(edit.points.size() == before.vertexCount());
    std::set<Index> used(edit.added.begin(), edit.added.end());
    Index next = 0;
    for (Index vertex = 0; vertex < edit.points.size(); ++vertex) {
        const Index now = edit.points[vertex];
        if (now == INVALID_ID) {
            continue;
        }
        BOOST_TEST(now == next++);
        used.insert(now);
        BOOST_TEST((valueOf<Influences>(before, Attributes::WEIGHTS, vertex) == valueOf<Influences>(after, Attributes::WEIGHTS, now)));
        BOOST_TEST((valueOf<glm::vec3>(before, TARGET, vertex) == valueOf<glm::vec3>(after, TARGET, now)));
        BOOST_TEST((valueOf<glm::vec3>(before, HELD, vertex) == valueOf<glm::vec3>(after, HELD, now)));
        BOOST_TEST((uvOf(before, vertex) == uvOf(after, now)));
    }
    BOOST_TEST(used.size() == after.vertexCount());
}

/** The result of an edit that is made, after checking what is true of every edit. **/
Recut done(const BRep& before, const BRep& after, const Edited& edit) {
    BOOST_REQUIRE_MESSAGE(edit.has_value(), (edit ? std::string() : edit.error().reason));
    checkKept(before, after, *edit);
    return *edit;
}

/** Why an edit was refused, after checking that it changed nothing. **/
std::string refusal(const BRep& before, const BRep& after, const Edited& edit) {
    BOOST_TEST(before.changes() == after.changes());
    BOOST_TEST((before.attributes() == after.attributes()));
    BOOST_TEST(before.vertexCount() == after.vertexCount());
    return edit ? std::string() : edit.error().reason;
}

bool near(float first, float second) {
    return std::abs(first - second) < 1.0e-5F;
}

bool near(const glm::vec2& first, const glm::vec2& second) {
    return near(first.x, second.x) && near(first.y, second.y);
}

BOOST_AUTO_TEST_CASE(a_point_added_takes_its_values_from_its_triangle) {
    const BRep before = [] {
        BRep mesh = built({{0.0F, 0.0F}, {4.0F, 0.0F}, {0.0F, 4.0F}}, {{0, 1, 2}});
        dress(&mesh);
        return mesh;
    }();
    BRep mesh = before;
    const Recut edit = done(before, mesh, v3d::brep::flat::addPoints(mesh, {{1.0F, 2.0F}}));
    BOOST_TEST(edit.cut);
    BOOST_TEST_REQUIRE(edit.added == std::vector<Index>{3}, boost::test_tools::per_element());
    BOOST_TEST(mesh.faceCount() == 3);
    BOOST_TEST((mesh.vertex(3)->point() == glm::vec3(1.0F, 2.0F, 0.0F)));

    // the place is a quarter of the first and second points, and half of the third
    const std::array<float, 3> shares{0.25F, 0.25F, 0.5F};
    glm::vec2 target(0.0F);
    glm::vec2 held(0.0F);
    float upper = 0.0F;
    for (Index vertex = 0; vertex < 3; ++vertex) {
        target += shares[vertex] * glm::vec2(valueOf<glm::vec3>(before, TARGET, vertex));
        held += shares[vertex] * glm::vec2(valueOf<glm::vec3>(before, HELD, vertex));
        upper += shares[vertex] * before.attributes().values<Influences>(Attributes::WEIGHTS)->at(vertex)[0].weight;
    }
    BOOST_TEST(near(glm::vec2(mesh.attributes().values<glm::vec3>(TARGET)->at(3)), target));
    BOOST_TEST(near(glm::vec2(mesh.attributes().values<glm::vec3>(HELD)->at(3)), held));
    const Influences weights = mesh.attributes().values<Influences>(Attributes::WEIGHTS)->at(3);
    BOOST_REQUIRE(weights.size() == 2);
    BOOST_TEST(near(weights[0].weight, upper));
    BOOST_TEST(near(weights[1].weight, 1.0F - upper));
    BOOST_TEST(near(uvOf(mesh, 3), uvAt({1.0F, 2.0F})));
}

BOOST_AUTO_TEST_CASE(points_added_come_after_the_others_in_order) {
    const BRep before = meshOf(sleeve());
    BRep mesh = before;
    const Recut edit = done(before, mesh, v3d::brep::flat::addPoints(mesh, {{5.0F, 8.0F}, {5.0F, 2.0F}}));
    BOOST_TEST(edit.added == (std::vector<Index>{6, 7}), boost::test_tools::per_element());
    BOOST_TEST((mesh.vertex(6)->point() == glm::vec3(5.0F, 8.0F, 0.0F)));
    BOOST_TEST((mesh.vertex(7)->point() == glm::vec3(5.0F, 2.0F, 0.0F)));
    BOOST_TEST(areaOf(mesh) == 100.0);
}

BOOST_AUTO_TEST_CASE(a_point_added_on_a_fixed_edge_or_an_outline_becomes_a_point_of_it) {
    Shape shape = sleeve();
    shape.edges = {{4, 5}};
    const BRep before = meshOf(shape);
    BRep mesh = before;
    done(before, mesh, v3d::brep::flat::addPoints(mesh, {{5.0F, 5.0F}, {5.0F, 0.0F}}));
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{{4, 6}, {5, 6}}));
    BOOST_TEST((outlineOf(mesh) == std::set<Ends>{{0, 7}, {1, 7}, {1, 2}, {2, 3}, {0, 3}}));
}

BOOST_AUTO_TEST_CASE(a_point_outside_a_mesh_or_on_another_is_not_added) {
    const BRep before = meshOf(holed());
    BRep mesh = before;
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPoints(mesh, {{1.0F, 1.0F}, {12.0F, 1.0F}})) == "Could not edit the mesh: (12, 1) is outside it");
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPoints(mesh, {{5.0F, 5.0F}})) == "Could not edit the mesh: (5, 5) is outside it");
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPoints(mesh, {{4.0F, 4.0F}})).contains("points 4 and 8 are in the same place"));
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPoints(mesh, {{std::numeric_limits<float>::quiet_NaN(), 5.0F}})) != "");
}

BOOST_AUTO_TEST_CASE(an_edit_of_nothing_changes_nothing) {
    const BRep before = meshOf(sleeve());
    BRep mesh = before;
    for (const Edited& edit : {v3d::brep::flat::addPoints(mesh, {}), v3d::brep::flat::movePoints(mesh, {}), v3d::brep::flat::removePoints(mesh, {}),
        v3d::brep::flat::fixEdges(mesh, {}), v3d::brep::flat::movePoints(mesh, {{.point = 4, .to = {3.0F, 5.0F}}})}) {
        BOOST_TEST(!done(before, mesh, edit).cut);
        BOOST_TEST(mesh.changes() == before.changes());
    }
}

BOOST_AUTO_TEST_CASE(an_outline_runs_through_a_point_added_on_it) {
    // no float is exactly on these sides at these shares
    const BRep before = meshOf(Shape::of({{{0.1F, 0.2F}, {9.7F, 1.3F}, {4.9F, 8.1F}}}));
    for (const float share : {0.1F, 0.3F, 0.7F, 0.9F}) {
        for (const std::array<Index, 2>& side : {std::array<Index, 2>{0, 1}, {1, 2}, {0, 2}, {2, 1}}) {
            BRep mesh = before;
            const Recut edit = done(before, mesh, v3d::brep::flat::addPointOnEdge(mesh, side, share));
            BOOST_TEST(edit.added == std::vector<Index>{3}, boost::test_tools::per_element());
            BOOST_TEST(mesh.faceCount() == 2);
            const std::set<Ends> outline = outlineOf(mesh);
            BOOST_TEST(outline.size() == 4);
            BOOST_TEST(outline.contains(ends(side[0], 3)));
            BOOST_TEST(outline.contains(ends(side[1], 3)));
            const glm::vec2 place(mesh.vertex(3)->point());
            const glm::vec2 from(before.vertex(side[0])->point());
            const glm::vec2 to(before.vertex(side[1])->point());
            BOOST_TEST(near(place, from + ((to - from) * share)));
            BOOST_TEST(near(uvOf(mesh, 3), uvAt(place)));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_runs_through_a_point_added_on_it) {
    Shape shape = Shape::of({{{0.1F, 0.2F}, {9.7F, 1.3F}, {8.3F, 9.1F}, {0.7F, 8.9F}}});
    shape.edges = {{0, 2}};
    const BRep before = meshOf(shape);
    BRep mesh = before;
    done(before, mesh, v3d::brep::flat::addPointOnEdge(mesh, {2, 0}, 0.3F));
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{{0, 4}, {2, 4}}));

    BRep loose = before;
    BOOST_REQUIRE(v3d::brep::flat::releaseEdges(loose, {edgesOf(loose).at({0, 2})}).value());
    const BRep released = loose;
    done(released, loose, v3d::brep::flat::addPointOnEdge(loose, {0, 2}, 0.5F));
    BOOST_TEST(fixedOf(loose).empty());
    BOOST_TEST(loose.faceCount() == 4);
}

BOOST_AUTO_TEST_CASE(a_point_on_no_edge_or_at_an_end_is_not_added) {
    const BRep before = meshOf(holed());
    BRep mesh = before;
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPointOnEdge(mesh, {0, 6}, 0.5F)).contains("no edge joins points 0 and 6"));
    for (const float share : {0.0F, 1.0F, -1.0F, std::numeric_limits<float>::quiet_NaN()}) {
        BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPointOnEdge(mesh, {0, 1}, share)).contains("expected between 0 and 1"));
    }
}

BOOST_AUTO_TEST_CASE(a_small_move_keeps_the_triangles) {
    Shape shape = sleeve();
    shape.edges = {{4, 5}};
    const BRep before = meshOf(shape);
    BRep mesh = before;
    const Recut edit = done(before, mesh, v3d::brep::flat::movePoints(mesh, {{.point = 4, .to = {3.5F, 5.5F}}, {.point = 0, .to = {-1.0F, -1.0F}}}));
    BOOST_TEST(!edit.cut);
    BOOST_TEST(mesh.changes() == before.changes() + 1);
    BOOST_TEST((mesh.vertex(4)->point() == glm::vec3(3.5F, 5.5F, 0.0F)));
    BOOST_TEST((mesh.vertex(0)->point() == glm::vec3(-1.0F, -1.0F, 0.0F)));
    BOOST_TEST((edgesOf(mesh) == edgesOf(before)));
    BOOST_TEST((mesh.attributes() == before.attributes()));
}

BOOST_AUTO_TEST_CASE(a_move_that_turns_a_triangle_over_cuts_the_mesh_again) {
    const BRep before = meshOf(sleeve());
    BRep mesh = before;
    // the point crosses to the other side of the one beside it
    const Recut edit = done(before, mesh, v3d::brep::flat::movePoints(mesh, {{.point = 4, .to = {9.0F, 5.0F}}}));
    BOOST_TEST(edit.cut);
    BOOST_TEST(edit.added.empty());
    BOOST_TEST((mesh.vertex(4)->point() == glm::vec3(9.0F, 5.0F, 0.0F)));
    BOOST_TEST(areaOf(mesh) == 100.0);
    // a point on the outline leaves a triangle with no area, and the outline runs through it
    BRep flat = before;
    BOOST_TEST(done(before, flat, v3d::brep::flat::movePoints(flat, {{.point = 4, .to = {0.0F, 5.0F}}})).cut);
    BOOST_TEST(outlineOf(flat).contains({0, 4}));
}

BOOST_AUTO_TEST_CASE(a_mesh_mirrored_keeps_its_triangles) {
    const BRep before = meshOf(holed());
    BRep mesh = before;
    std::vector<v3d::brep::flat::Move> moves;
    for (Index vertex = 0; vertex < mesh.vertexCount(); ++vertex) {
        const glm::vec3 point = mesh.vertex(vertex)->point();
        moves.push_back({.point = vertex, .to = {-point.x, point.y}});
    }
    const Edited edit = v3d::brep::flat::movePoints(mesh, moves);
    BOOST_REQUIRE(edit.has_value());
    BOOST_TEST(!edit->cut);
    BOOST_TEST(areaOf(mesh) == -96.0);
    BOOST_TEST(mesh.face(0)->normal().z < -0.999F);
    // the hole is still one, and a later cut keeps the way the faces turn
    BOOST_REQUIRE(v3d::brep::flat::addPoints(mesh, {{-1.0F, 5.0F}}).has_value());
    BOOST_TEST(areaOf(mesh) == -96.0);
    BOOST_TEST(mesh.validateStrict().has_value());
}

BOOST_AUTO_TEST_CASE(a_move_that_breaks_the_outlines_is_refused) {
    const BRep before = meshOf(holed());
    BRep mesh = before;
    const auto moved = [&](const std::vector<v3d::brep::flat::Move>& moves) { return refusal(before, mesh, v3d::brep::flat::movePoints(mesh, moves)); };
    BOOST_TEST(moved({{.point = 0, .to = {11.0F, 5.0F}}}).contains(" crosses "));
    BOOST_TEST(moved({{.point = 0, .to = {10.0F, 0.0F}}}).contains("points 0 and 1 are in the same place"));
    BOOST_TEST(moved({{.point = 4, .to = {20.0F, 4.0F}}, {.point = 4, .to = {4.0F, 4.0F}}}).contains("point 4 is moved twice"));
    BOOST_TEST(moved({{.point = 9, .to = {1.0F, 1.0F}}}).contains("it has no point 9"));
    BOOST_TEST(moved({{.point = 0, .to = {std::numeric_limits<float>::infinity(), 0.0F}}}).contains("point 0 is not finite"));
    std::vector<v3d::brep::flat::Move> out;
    for (Index vertex = 4; vertex < 8; ++vertex) {
        out.push_back({.point = vertex, .to = glm::vec2(before.vertex(vertex)->point()) + glm::vec2(20.0F, 0.0F)});
    }
    BOOST_TEST(moved(out) == "Could not edit the mesh: the hole through point 4 would be outside the mesh");
}

BOOST_AUTO_TEST_CASE(an_island_moved_inside_another_is_refused) {
    const BRep before = meshOf(Shape::of({squareAt({0.0F, 0.0F}, 10.0F), squareAt({20.0F, 0.0F}, 2.0F)}));
    BRep mesh = before;
    std::vector<v3d::brep::flat::Move> moves;
    for (Index vertex = 4; vertex < 8; ++vertex) {
        moves.push_back({.point = vertex, .to = glm::vec2(before.vertex(vertex)->point()) + glm::vec2(-16.0F, 4.0F)});
    }
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::movePoints(mesh, moves)) == "Could not edit the mesh: the outline through point 4 would be inside another");
}

/**
 * Points that slide take the UV of their new place, past the sides of the mesh too and when it is
 * cut again. The rest keep the one they have.
 **/
BOOST_AUTO_TEST_CASE(the_image_stays_where_it_is_under_points_that_slide) {
    const BRep before = meshOf(sleeve());
    BRep mesh = before;
    const Edited edit = v3d::brep::flat::slidePoints(mesh, {{.point = 4, .to = {9.0F, 5.0F}}, {.point = 0, .to = {-3.0F, -2.0F}}, {.point = 1, .to = {10.0F, 0.0F}}});
    BOOST_REQUIRE(edit.has_value());
    BOOST_TEST(edit->cut);
    BOOST_TEST(near(uvOf(mesh, 4), uvAt({9.0F, 5.0F})));
    BOOST_TEST(near(uvOf(mesh, 0), uvAt({-3.0F, -2.0F})));
    for (const Index vertex : {1U, 2U, 3U, 5U}) {
        BOOST_TEST((uvOf(mesh, vertex) == uvOf(before, vertex)));
    }
    for (Index vertex = 0; vertex < mesh.vertexCount(); ++vertex) {
        BOOST_TEST((valueOf<Influences>(mesh, Attributes::WEIGHTS, vertex) == valueOf<Influences>(before, Attributes::WEIGHTS, vertex)));
        BOOST_TEST((valueOf<glm::vec3>(mesh, TARGET, vertex) == valueOf<glm::vec3>(before, TARGET, vertex)));
    }

    BRep still = before;
    BOOST_TEST(v3d::brep::flat::slidePoints(still, {{.point = 1, .to = {10.0F, 0.0F}}}).has_value());
    BOOST_TEST(still.changes() == before.changes());
    BOOST_TEST(refusal(before, still, v3d::brep::flat::slidePoints(still, {{.point = 9, .to = {1.0F, 1.0F}}})).contains("it has no point 9"));
    still.attributes().remove(Attributes::UV);
    const BRep bare = still;
    BOOST_TEST(refusal(bare, still, v3d::brep::flat::slidePoints(still, {{.point = 4, .to = {4.0F, 5.0F}}})) == "Could not edit the mesh: the mesh has no UVs");
}

/**
 * A mesh with other outlines has its values from the nearest places of the one before, and its
 * image where it was.
 **/
BOOST_AUTO_TEST_CASE(other_outlines_take_the_values_of_the_mesh_they_replace) {
    Shape shape = sleeve();
    shape.edges = {{4, 5}};
    BRep before = meshOf(shape);
    before.slots() = {"skin"};
    BRep mesh = before;
    // points 0 to 3, then 4 to 6 of an island past the side
    const Edited edit = v3d::brep::flat::replaceOutlines(mesh, {squareAt({3.0F, 0.0F}, 7.0F), {{12.0F, 0.0F}, {14.0F, 0.0F}, {12.0F, 4.0F}}}, 2.0F);
    BOOST_REQUIRE_MESSAGE(edit.has_value(), (edit ? std::string() : edit.error().reason));
    BOOST_TEST(edit->cut);
    BOOST_TEST(edit->released == 1U);
    BOOST_TEST(edit->added.size() == mesh.vertexCount());
    BOOST_TEST(edit->points.size() == before.vertexCount());
    BOOST_TEST(std::ranges::all_of(edit->points, [](Index point) { return point == INVALID_ID; }));
    BOOST_TEST(mesh.vertexCount() > 7U);
    BOOST_TEST(mesh.validateStrict().has_value());
    BOOST_TEST(near(static_cast<float>(areaOf(mesh)), 53.0F));
    BOOST_TEST(fixedOf(mesh).empty());
    BOOST_TEST((mesh.groups() == before.groups()));
    BOOST_TEST((mesh.slots() == before.slots()));
    for (Index vertex = 0; vertex < mesh.vertexCount(); ++vertex) {
        BOOST_TEST(near(uvOf(mesh, vertex), uvAt(glm::vec2(mesh.vertex(vertex)->point()))));
    }
    // point 1 is where one was, and point 4 is nearest to that one as well
    for (const Index vertex : {1U, 4U}) {
        BOOST_TEST((valueOf<Influences>(mesh, Attributes::WEIGHTS, vertex) == valueOf<Influences>(before, Attributes::WEIGHTS, 1)));
        BOOST_TEST((valueOf<glm::vec3>(mesh, TARGET, vertex) == valueOf<glm::vec3>(before, TARGET, 1)));
    }

    BRep same = before;
    BOOST_TEST(refusal(before, same, v3d::brep::flat::replaceOutlines(same, {})).contains("no outline"));
    BOOST_TEST(!refusal(before, same, v3d::brep::flat::replaceOutlines(same, {squareAt({0.0F, 0.0F}, 1.0F)}, -1.0F)).empty());
}

BOOST_AUTO_TEST_CASE(a_point_removed_leaves_the_others_as_they_were) {
    Shape shape = sleeve();
    shape.points.emplace_back(5.0F, 8.0F);
    shape.edges = {{4, 5}, {5, 6}};
    const BRep before = meshOf(shape);
    BRep mesh = before;
    const Recut edit = done(before, mesh, v3d::brep::flat::removePoints(mesh, {4}));
    BOOST_TEST(edit.cut);
    BOOST_TEST(edit.released == 1);
    BOOST_TEST(edit.points == (std::vector<Index>{0, 1, 2, 3, INVALID_ID, 4, 5}), boost::test_tools::per_element());
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{{4, 5}}));
    BOOST_TEST(areaOf(mesh) == 100.0);
}

BOOST_AUTO_TEST_CASE(an_outline_closes_past_a_point_removed_from_it) {
    const BRep before = meshOf(Shape::of({{{0.0F, 0.0F}, {10.0F, 0.0F}, {14.0F, 5.0F}, {10.0F, 10.0F}, {0.0F, 10.0F}}, squareAt({4.0F, 4.0F}, 2.0F)}));
    BRep mesh = before;
    done(before, mesh, v3d::brep::flat::removePoints(mesh, {2}));
    BOOST_TEST(areaOf(mesh) == 96.0);
    // a hole with no point left is filled
    BRep filled = before;
    done(before, filled, v3d::brep::flat::removePoints(filled, {5, 6, 7, 8}));
    BOOST_TEST(areaOf(filled) == 120.0);
    BOOST_TEST(filled.vertexCount() == 5);
}

BOOST_AUTO_TEST_CASE(a_removal_the_shape_does_not_allow_is_refused) {
    const BRep before = meshOf(holed());
    BRep mesh = before;
    const auto removed = [&](const std::vector<Index>& points) { return refusal(before, mesh, v3d::brep::flat::removePoints(mesh, points)); };
    BOOST_TEST(removed({4, 5}).contains("an outline has 2 points, expected 3 or more"));
    BOOST_TEST(removed({0, 1, 2, 3}) == "Could not edit the mesh: the hole through point 4 would be outside the mesh");
    BOOST_TEST(removed({0, 1, 2, 3, 4, 5, 6, 7}).contains("it has no outline"));
    BOOST_TEST(removed({8}).contains("it has no point 8"));

    // the reason names a point by its place in the mesh, and not among the points left
    const BRep inner = meshOf(sleeve());
    BRep changed = inner;
    BOOST_TEST(refusal(inner, changed, v3d::brep::flat::removePoints(changed, {2})).contains("point 5 is outside the outlines"));
}

BOOST_AUTO_TEST_CASE(an_edge_the_mesh_has_is_fixed_without_a_cut) {
    const BRep before = meshOf(sleeve());
    BRep mesh = before;
    const Recut edit = done(before, mesh, v3d::brep::flat::fixEdges(mesh, {{5, 4}, {0, 1}}));
    BOOST_TEST(!edit.cut);
    BOOST_TEST((edgesOf(mesh) == edgesOf(before)));
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{{4, 5}, {0, 1}}));
    BOOST_TEST(mesh.changes() == before.changes() + 1);
    const BRep fixed = mesh;
    done(fixed, mesh, v3d::brep::flat::fixEdges(mesh, {{4, 5}}));
    BOOST_TEST(mesh.changes() == fixed.changes());
}

BOOST_AUTO_TEST_CASE(an_edge_the_mesh_does_not_have_is_cut_into_it) {
    const BRep before = meshOf(Shape::of({squareAt({0.0F, 0.0F}, 10.0F)}));
    const std::array<Index, 2> other = edgesOf(before).contains({0, 2}) ? std::array<Index, 2>{1, 3} : std::array<Index, 2>{0, 2};
    BRep mesh = before;
    BOOST_TEST(done(before, mesh, v3d::brep::flat::fixEdges(mesh, {other})).cut);
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{ends(other[0], other[1])}));
    // it is kept by a cut that would have made the other edge
    const BRep fixed = mesh;
    done(fixed, mesh, v3d::brep::flat::addPoints(mesh, {{5.0F, 0.5F}}));
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{ends(other[0], other[1])}));
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_through_a_point_is_marked_in_parts) {
    Shape shape = sleeve();
    shape.points.emplace_back(5.0F, 5.0F);
    const BRep before = meshOf(shape);
    BRep mesh = before;
    done(before, mesh, v3d::brep::flat::fixEdges(mesh, {{4, 5}}));
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{{4, 6}, {5, 6}}));
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_that_crosses_another_or_leaves_the_mesh_is_refused) {
    Shape shape = holed();
    shape.edges = {{0, 5}};
    const BRep before = meshOf(shape);
    BRep mesh = before;
    const auto fixed = [&](Index from, Index to) { return refusal(before, mesh, v3d::brep::flat::fixEdges(mesh, {{from, to}})); };
    BOOST_TEST(fixed(1, 4).contains(" crosses "));
    BOOST_TEST(fixed(0, 2).contains("the edge from point 0 to 2 leaves the outlines"));
    BOOST_TEST(fixed(4, 6).contains("the edge from point 4 to 6 leaves the outlines"));
    BOOST_TEST(fixed(1, 1).contains("both ends of an edge are point 1"));
    BOOST_TEST(fixed(1, 8).contains("it has no point 8"));
}

BOOST_AUTO_TEST_CASE(a_fixed_edge_is_released_without_a_cut) {
    Shape shape = sleeve();
    shape.edges = {{4, 5}, {0, 4}};
    const BRep before = meshOf(shape);
    BRep mesh = before;
    const Index edge = edgesOf(mesh).at({4, 5});
    BOOST_TEST(v3d::brep::flat::releaseEdges(mesh, {edge}).value());
    BOOST_TEST((fixedOf(mesh) == std::set<Ends>{{0, 4}}));
    BOOST_TEST((edgesOf(mesh) == edgesOf(before)));
    BOOST_TEST(mesh.changes() == before.changes() + 1);
    BOOST_TEST(!v3d::brep::flat::releaseEdges(mesh, {edge}).value());
    BOOST_TEST(mesh.changes() == before.changes() + 1);
    BOOST_TEST(!v3d::brep::flat::releaseEdges(mesh, {static_cast<Index>(mesh.fullEdgeCount())}).has_value());

    BRep unmarked = meshOf(sleeve());
    BOOST_TEST(!v3d::brep::flat::releaseEdges(unmarked, {0}).value());
    BOOST_TEST(unmarked.attributes().find(FIXED) == nullptr);
}

BOOST_AUTO_TEST_CASE(faces_and_edges_keep_their_values) {
    BRep before = meshOf(sleeve());
    BOOST_REQUIRE(v3d::brep::flat::fixEdges(before, {{4, 5}}).has_value());
    before.slots() = {"cloth", "trim"};
    std::vector<std::int32_t> materials;
    materials.reserve(before.faceCount());
    // the faces above the line of points 4 and 5 are in the second slot
    for (Index face = 0; face < before.faceCount(); ++face) {
        materials.push_back(v3d::brep::center(before, face).y > 5.0F ? 1 : 0);
    }
    put(&before, Attributes::MATERIAL, Domain::Face, Type::Int, materials);
    std::vector<float> creases(before.fullEdgeCount(), 0.0F);
    creases[edgesOf(before).at({4, 5})] = 3.0F;
    creases[edgesOf(before).at({0, 1})] = 2.0F;
    put(&before, Attributes::EDGE_CREASE, Domain::Edge, Type::Float, creases);
    BRep mesh = before;
    done(before, mesh, v3d::brep::flat::addPoints(mesh, {{5.0F, 6.0F}}));
    for (Index face = 0; face < mesh.faceCount(); ++face) {
        const glm::vec3 middle = v3d::brep::center(mesh, face);
        if (middle.x > 3.0F && middle.x < 7.0F) {
            BOOST_TEST(mesh.attributes().values<std::int32_t>(Attributes::MATERIAL)->at(face) == (middle.y > 5.0F ? 1 : 0));
        }
    }
    const std::vector<float>& kept = *mesh.attributes().values<float>(Attributes::EDGE_CREASE);
    BOOST_TEST(kept[edgesOf(mesh).at({4, 5})] == 3.0F);
    BOOST_TEST(kept[edgesOf(mesh).at({0, 1})] == 2.0F);
    BOOST_TEST(std::ranges::count(kept, 0.0F) == static_cast<std::ptrdiff_t>(kept.size()) - 2);
}

BOOST_AUTO_TEST_CASE(a_mesh_that_folds_over_itself_is_refused) {
    // the second triangle lies on the first
    BRep folded = built({{0.0F, 0.0F}, {4.0F, 0.0F}, {2.0F, 4.0F}, {2.0F, 3.0F}}, {{0, 1, 2}, {1, 0, 3}});
    dress(&folded);
    const BRep before = folded;
    const std::string reason = "Could not edit the mesh: it folds over itself or has no area";
    BOOST_TEST(refusal(before, folded, v3d::brep::flat::addPoints(folded, {{2.0F, 1.0F}})) == reason);
    BOOST_TEST(refusal(before, folded, v3d::brep::flat::addPointOnEdge(folded, {0, 1}, 0.5F)) == reason);
    BOOST_TEST(refusal(before, folded, v3d::brep::flat::movePoints(folded, {{.point = 3, .to = {2.0F, 2.0F}}})) == reason);
    BOOST_TEST(refusal(before, folded, v3d::brep::flat::removePoints(folded, {3})) == reason);
    BOOST_TEST(refusal(before, folded, v3d::brep::flat::fixEdges(folded, {{0, 1}})) == reason);

    // two parts face the same way and overlap
    BRep over = built({{0.0F, 0.0F}, {4.0F, 0.0F}, {0.0F, 4.0F}, {1.0F, 1.0F}, {5.0F, 1.0F}, {1.0F, 5.0F}}, {{0, 1, 2}, {3, 4, 5}});
    dress(&over);
    const BRep overlapping = over;
    BOOST_TEST(refusal(overlapping, over, v3d::brep::flat::addPoints(over, {{0.5F, 0.5F}})).contains(" crosses "));
}

BOOST_AUTO_TEST_CASE(a_point_with_several_uvs_is_refused) {
    BRep mesh = meshOf(Shape::of({squareAt({0.0F, 0.0F}, 10.0F)}));
    const Ends shared = edgesOf(mesh).contains({0, 2}) ? Ends{0, 2} : Ends{1, 3};
    for (Index half = 0; half < mesh.edgeCount(); ++half) {
        if (mesh.edge(half)->vertex() == shared.first) {
            mesh.attributes().values<glm::vec2>(Attributes::UV)->at(half) = {0.5F, 0.5F};
            break;
        }
    }
    const BRep before = mesh;
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::addPoints(mesh, {{5.0F, 1.0F}})) ==
        "Could not edit the mesh: point " + std::to_string(shared.first) + " has several UVs");
}

BOOST_AUTO_TEST_CASE(a_mesh_that_is_not_a_flat_sheet_is_refused) {
    BRep empty;
    BOOST_TEST(!v3d::brep::flat::addPoints(empty, {{0.0F, 0.0F}}).has_value());

    BRep raised = meshOf(sleeve());
    raised.vertex(4)->point({3.0F, 5.0F, 1.0F});
    const BRep before = raised;
    BOOST_TEST(refusal(before, raised, v3d::brep::flat::addPoints(raised, {{1.0F, 1.0F}})).contains("point 4 is not in the plane z = 0"));

    BRep misnamed = meshOf(sleeve());
    put(&misnamed, FIXED, Domain::Point, Type::Bool, std::vector<bool>(misnamed.vertexCount(), false));
    const BRep other = misnamed;
    BOOST_TEST(refusal(other, misnamed, v3d::brep::flat::fixEdges(misnamed, {{0, 1}})).contains("fixed_edge is not a Bool on edges"));
    BOOST_TEST(!v3d::brep::flat::releaseEdges(misnamed, {0}).has_value());
}

BOOST_AUTO_TEST_CASE(a_vertex_that_no_face_uses_goes_when_the_mesh_is_cut) {
    BRep mesh = built({{0.0F, 0.0F}, {50.0F, 50.0F}, {4.0F, 0.0F}, {0.0F, 4.0F}}, {{0, 2, 3}});
    const BRep before = mesh;
    BOOST_TEST(refusal(before, mesh, v3d::brep::flat::removePoints(mesh, {1})).contains("point 1 is in no face"));
    const Edited edit = v3d::brep::flat::addPoints(mesh, {{1.0F, 1.0F}});
    BOOST_REQUIRE(edit.has_value());
    BOOST_TEST(edit->points == (std::vector<Index>{0, INVALID_ID, 1, 2}), boost::test_tools::per_element());
    BOOST_TEST(edit->added == std::vector<Index>{3}, boost::test_tools::per_element());
    BOOST_TEST(mesh.vertexCount() == 4);
}

BOOST_AUTO_TEST_CASE(a_face_of_many_corners_is_cut_into_triangles) {
    const v3d::brep::build::Polygons polygons = v3d::brep::build::Polygons::of({{{0.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}, {4.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 0.0F},
        {1.0F, 4.0F, 0.0F}, {0.0F, 4.0F, 0.0F}}});
    v3d::brep::build::Options options;
    options.winding = v3d::brep::build::Winding::CounterClockwise;
    const auto made = v3d::brep::build::mesh(polygons, options);
    BOOST_REQUIRE(made.has_value());
    BRep mesh(*made->mesh);
    dress(&mesh);
    const BRep before = mesh;
    done(before, mesh, v3d::brep::flat::addPoints(mesh, {{0.5F, 0.5F}}));
    BOOST_TEST(areaOf(mesh) == 7.0);
    BOOST_TEST(mesh.faceCount() == 6);
}

BOOST_AUTO_TEST_CASE(edits_in_any_order_keep_a_mesh_sound) {
    v3d::type::Random random(11);
    Shape shape = holed();
    shape.edges = {{0, 4}, {2, 6}};
    BRep mesh = meshOf(shape);
    const auto somewhere = [&random] {
        return glm::vec2(static_cast<float>(random.below(1000)) / 100.0F, static_cast<float>(random.below(1000)) / 100.0F);
    };
    std::array<int, 5> made{};
    for (int turn = 0; turn < 600; ++turn) {
        const BRep before = mesh;
        const auto count = static_cast<Index>(mesh.vertexCount());
        const Index from = random.below(count);
        const Index kind = random.below(static_cast<Index>(made.size()));
        const Edited edit = [&]() -> Edited {
            switch (kind) {
                case 0:
                    return v3d::brep::flat::addPoints(mesh, {somewhere()});
                case 1:
                    return v3d::brep::flat::movePoints(mesh, {{.point = from, .to = somewhere()}});
                case 2:
                    return v3d::brep::flat::fixEdges(mesh, {{from, (from + 1 + random.below(count - 1)) % count}});
                case 3: {
                    const std::map<Ends, Index> edges = edgesOf(mesh);
                    const auto edge = std::next(edges.begin(), random.below(static_cast<Index>(edges.size())));
                    return v3d::brep::flat::addPointOnEdge(mesh, {edge->first.first, edge->first.second}, 0.4F);
                }
                default:
                    return v3d::brep::flat::removePoints(mesh, {from});
            }
        }();
        if (!edit) {
            BOOST_TEST(refusal(before, mesh, edit) != "");
            continue;
        }
        ++made[kind];
        checkKept(before, mesh, *edit);
        // each fixed edge is still one, unless a point was removed or put on it
        if (kind == 1 || kind == 2) {
            for (const Ends& fixed : fixedOf(before)) {
                BOOST_TEST((fixedOf(mesh).contains(fixed) || edit->cut));
            }
        }
    }
    for (const int count : made) {
        BOOST_TEST(count > 10);
    }
}

};  // namespace
