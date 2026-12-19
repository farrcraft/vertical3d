/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec4.hpp>

namespace {

using v3d::brep::Assigned;
using v3d::brep::Attributes;
using v3d::brep::Domain;
using v3d::brep::Index;
using v3d::brep::Type;

constexpr glm::vec4 RED{ 1.0F, 0.0F, 0.0F, 1.0F };
constexpr glm::vec4 BLUE{ 0.0F, 0.0F, 1.0F, 1.0F };

/**
 * Why an assignment refused, or nothing when it ran.
 **/
std::string refusal(const Assigned& assigned) {
    return assigned ? std::string() : assigned.error().reason;
}

/**
 * Whether an assignment ran and changed the mesh.
 **/
bool changed(const Assigned& assigned) {
    return assigned.has_value() && *assigned;
}

/**
 * Whether an assignment ran and left the mesh as it was.
 **/
bool unchanged(const Assigned& assigned) {
    return assigned.has_value() && !*assigned;
}

BOOST_AUTO_TEST_CASE(brep_set_sharp_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();
    const std::uint64_t before = mesh->changes();

    // a smooth edge in a mesh with no sharp attribute makes none
    BOOST_CHECK(unchanged(v3d::brep::setSharp(*mesh, { 3 }, false)));
    BOOST_CHECK(mesh->attributes().find(Attributes::SHARP) == nullptr);
    BOOST_CHECK_EQUAL(mesh->changes(), before);

    BOOST_CHECK(changed(v3d::brep::setSharp(*mesh, { 3, 5 }, true)));
    const std::vector<bool>& sharp = *mesh->attributes().values<bool>(Attributes::SHARP);
    BOOST_REQUIRE_EQUAL(sharp.size(), mesh->fullEdgeCount());
    for (Index edge = 0; edge < mesh->fullEdgeCount(); edge++) {
        BOOST_CHECK_EQUAL(sharp[edge], edge == 3 || edge == 5);
    }
    BOOST_CHECK_GT(mesh->changes(), before);

    // setting what is set changes nothing, and clearing one leaves the other
    BOOST_CHECK(unchanged(v3d::brep::setSharp(*mesh, { 3 }, true)));
    BOOST_CHECK(changed(v3d::brep::setSharp(*mesh, { 3 }, false)));
    BOOST_CHECK(!mesh->attributes().values<bool>(Attributes::SHARP)->at(3));
    BOOST_CHECK(mesh->attributes().values<bool>(Attributes::SHARP)->at(5));

    BOOST_CHECK_EQUAL(refusal(v3d::brep::setSharp(*mesh, { 12 }, true)), "the mesh has no edge 12");
    BOOST_CHECK(mesh->validateStrict().has_value());
}

BOOST_AUTO_TEST_CASE(brep_set_flat_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();

    // a mesh with no flat attribute is flat already
    BOOST_CHECK(unchanged(v3d::brep::setFlat(*mesh, { 0, 1 }, true)));
    BOOST_CHECK(mesh->attributes().find(Attributes::FLAT) == nullptr);

    // a smooth face makes the attribute, with every other face flat as it was
    BOOST_CHECK(changed(v3d::brep::setFlat(*mesh, { 2 }, false)));
    const std::vector<bool>& flat = *mesh->attributes().values<bool>(Attributes::FLAT);
    BOOST_REQUIRE_EQUAL(flat.size(), mesh->faceCount());
    for (Index face = 0; face < mesh->faceCount(); face++) {
        BOOST_CHECK_EQUAL(flat[face], face != 2);
    }

    BOOST_CHECK_EQUAL(refusal(v3d::brep::setFlat(*mesh, { 6 }, false)), "the mesh has no face 6");

    // an attribute of the name that is not a Bool on faces is refused, and kept as it is
    const boost::shared_ptr<v3d::brep::BRep> other = v3d::brep::cube();
    BOOST_REQUIRE(other->attributes().add(Attributes::FLAT, Domain::Point, Type::Bool, other->vertexCount()).has_value());
    BOOST_CHECK_EQUAL(refusal(v3d::brep::setFlat(*other, { 0 }, false)), "the mesh's flat attribute is of another domain or type");
    BOOST_CHECK(other->attributes().find(Attributes::FLAT)->domain == Domain::Point);
}

BOOST_AUTO_TEST_CASE(brep_set_crease_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();

    BOOST_CHECK(unchanged(v3d::brep::setCrease(*mesh, Domain::Edge, { 0 }, 0.0F)));
    BOOST_CHECK(mesh->attributes().find(Attributes::EDGE_CREASE) == nullptr);
    BOOST_CHECK_EQUAL(v3d::brep::creaseOf(*mesh, Domain::Edge, { 0 }), 0.0F);

    // edges and points keep their creases apart, and a sharpness past either end is clamped
    BOOST_CHECK(changed(v3d::brep::setCrease(*mesh, Domain::Edge, { 0, 4 }, 2.5F)));
    BOOST_CHECK(changed(v3d::brep::setCrease(*mesh, Domain::Point, { 7 }, 40.0F)));
    const std::vector<float>& edges = *mesh->attributes().values<float>(Attributes::EDGE_CREASE);
    BOOST_REQUIRE_EQUAL(edges.size(), mesh->fullEdgeCount());
    BOOST_CHECK_EQUAL(edges[0], 2.5F);
    BOOST_CHECK_EQUAL(edges[4], 2.5F);
    BOOST_CHECK_EQUAL(edges[1], 0.0F);
    BOOST_CHECK_EQUAL(v3d::brep::creaseOf(*mesh, Domain::Edge, { 0, 1 }), 1.25F);
    BOOST_CHECK_EQUAL(v3d::brep::creaseOf(*mesh, Domain::Edge, {}), 0.0F);
    BOOST_CHECK_EQUAL(v3d::brep::creaseOf(*mesh, Domain::Edge, { 12 }), 0.0F);
    const std::vector<float>& points = *mesh->attributes().values<float>(Attributes::POINT_CREASE);
    BOOST_REQUIRE_EQUAL(points.size(), mesh->vertexCount());
    BOOST_CHECK_EQUAL(points[7], v3d::brep::GREATEST_CREASE);
    BOOST_CHECK(changed(v3d::brep::setCrease(*mesh, Domain::Point, { 7 }, -1.0F)));
    BOOST_CHECK_EQUAL(mesh->attributes().values<float>(Attributes::POINT_CREASE)->at(7), 0.0F);

    BOOST_CHECK_EQUAL(refusal(v3d::brep::setCrease(*mesh, Domain::Face, { 0 }, 1.0F)), "a crease is on edges or points");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::setCrease(*mesh, Domain::Point, { 8 }, 1.0F)), "the mesh has no vertex 8");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::setCrease(*mesh, Domain::Edge, { 0 }, std::numeric_limits<float>::quiet_NaN())),
        "a crease's sharpness is a number from 0 to 10");
    BOOST_CHECK(mesh->validate().has_value());
}

BOOST_AUTO_TEST_CASE(brep_set_color_on_points_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();

    // painting points white in a mesh with no colour makes none
    BOOST_CHECK(unchanged(v3d::brep::setColor(*mesh, Domain::Point, { 0 }, v3d::brep::UNPAINTED)));
    BOOST_CHECK(mesh->attributes().find(Attributes::COLOR) == nullptr);

    BOOST_CHECK(changed(v3d::brep::setColor(*mesh, Domain::Point, { 1, 2 }, RED)));
    const v3d::brep::Layer* layer = mesh->attributes().find(Attributes::COLOR);
    BOOST_REQUIRE(layer != nullptr);
    BOOST_CHECK(layer->domain == Domain::Point);
    BOOST_CHECK(layer->type == Type::Color);
    const std::vector<glm::vec4>& colours = *mesh->attributes().values<glm::vec4>(Attributes::COLOR);
    for (Index vertex = 0; vertex < mesh->vertexCount(); vertex++) {
        BOOST_CHECK(colours[vertex] == (vertex == 1 || vertex == 2 ? RED : v3d::brep::UNPAINTED));
    }
    BOOST_CHECK(unchanged(v3d::brep::setColor(*mesh, Domain::Point, { 1 }, RED)));
    BOOST_CHECK((v3d::brep::colorOf(*mesh, Domain::Point, { 1, 0 }) == glm::vec4(1.0F, 0.5F, 0.5F, 1.0F)));

    BOOST_CHECK_EQUAL(refusal(v3d::brep::setColor(*mesh, Domain::Point, { 0 }, glm::vec4(-1.0F, 0.0F, 0.0F, 1.0F))),
        "each part of a colour is a number of 0 or more");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::setColor(*mesh, Domain::Edge, { 0 }, RED)), "a colour is painted on points or faces");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::setColor(*mesh, Domain::Face, { 6 }, RED)), "the mesh has no face 6");
}

BOOST_AUTO_TEST_CASE(brep_set_color_on_faces_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();

    // a face is painted on its corners, so the faces beside it keep their colour at the points
    // they share with it
    BOOST_CHECK(changed(v3d::brep::setColor(*mesh, Domain::Face, { 0 }, RED)));
    const v3d::brep::Layer* layer = mesh->attributes().find(Attributes::COLOR);
    BOOST_REQUIRE(layer != nullptr);
    BOOST_CHECK(layer->domain == Domain::Corner);
    const std::vector<Index> painted = v3d::brep::faceLoop(*mesh, 0);
    const std::vector<glm::vec4>& colours = *mesh->attributes().values<glm::vec4>(Attributes::COLOR);
    BOOST_REQUIRE_EQUAL(colours.size(), mesh->edgeCount());
    for (Index corner = 0; corner < mesh->edgeCount(); corner++) {
        const bool onFace = mesh->edge(corner)->face() == 0;
        BOOST_CHECK(colours[corner] == (onFace ? RED : v3d::brep::UNPAINTED));
    }
    BOOST_CHECK_EQUAL(painted.size(), 4U);
    BOOST_CHECK((v3d::brep::colorOf(*mesh, Domain::Face, { 0 }) == RED));
    BOOST_CHECK((v3d::brep::colorOf(*mesh, Domain::Face, { 0, 1 }) == glm::vec4(1.0F, 0.5F, 0.5F, 1.0F)));

    // painting a point of a colour on corners paints every corner at it, on each face
    const Index vertex = mesh->edge(painted.front())->vertex();
    BOOST_CHECK(changed(v3d::brep::setColor(*mesh, Domain::Point, { vertex }, BLUE)));
    std::size_t blue = 0;
    for (Index corner = 0; corner < mesh->edgeCount(); corner++) {
        const glm::vec4& now = mesh->attributes().values<glm::vec4>(Attributes::COLOR)->at(corner);
        BOOST_CHECK_EQUAL(now == BLUE, mesh->edge(corner)->vertex() == vertex);
        blue += now == BLUE ? 1U : 0U;
    }
    BOOST_CHECK_EQUAL(blue, 3U);
    BOOST_CHECK((v3d::brep::colorOf(*mesh, Domain::Point, { vertex }) == BLUE));
    BOOST_CHECK(mesh->validate().has_value());
}

BOOST_AUTO_TEST_CASE(brep_set_color_moves_onto_corners_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = v3d::brep::cube();
    BOOST_REQUIRE(mesh->attributes().add("weight", Domain::Point, Type::Float, mesh->vertexCount()).has_value());
    BOOST_REQUIRE(changed(v3d::brep::setColor(*mesh, Domain::Point, { 0 }, RED)));
    BOOST_REQUIRE(mesh->attributes().add("after", Domain::Face, Type::Int, mesh->faceCount()).has_value());

    // a face whose points hold the colour already is not moved onto its corners
    std::vector<Index> points;
    for (const Index corner : v3d::brep::faceLoop(*mesh, 1)) {
        points.push_back(mesh->edge(corner)->vertex());
    }
    BOOST_REQUIRE(changed(v3d::brep::setColor(*mesh, Domain::Point, points, BLUE)));
    BOOST_CHECK(unchanged(v3d::brep::setColor(*mesh, Domain::Face, { 1 }, BLUE)));
    BOOST_CHECK(mesh->attributes().find(Attributes::COLOR)->domain == Domain::Point);
    const std::vector<glm::vec4> held = *mesh->attributes().values<glm::vec4>(Attributes::COLOR);
    BOOST_CHECK((v3d::brep::colorOf(*mesh, Domain::Face, { 1 }) == BLUE));

    // painting a face moves the colour onto the corners, each taking its point's, in its place
    // among the attributes
    BOOST_CHECK(changed(v3d::brep::setColor(*mesh, Domain::Face, { 2 }, RED)));
    const std::vector<v3d::brep::Layer>& layers = mesh->attributes().layers();
    BOOST_REQUIRE_EQUAL(layers.size(), 4U);
    BOOST_CHECK_EQUAL(layers[2].name, Attributes::COLOR);
    BOOST_CHECK(layers[2].domain == Domain::Corner);
    const std::vector<glm::vec4>& colours = *mesh->attributes().values<glm::vec4>(Attributes::COLOR);
    for (Index corner = 0; corner < mesh->edgeCount(); corner++) {
        const glm::vec4 expected = mesh->edge(corner)->face() == 2 ? RED : held[mesh->edge(corner)->vertex()];
        BOOST_CHECK(colours[corner] == expected);
    }
    BOOST_CHECK(mesh->validate().has_value());

    // a colour of another type is refused
    const boost::shared_ptr<v3d::brep::BRep> other = v3d::brep::cube();
    BOOST_REQUIRE(other->attributes().add(Attributes::COLOR, Domain::Point, Type::Float4, other->vertexCount()).has_value());
    BOOST_CHECK_EQUAL(refusal(v3d::brep::setColor(*other, Domain::Point, { 0 }, RED)),
        "the mesh's color attribute is not a colour on points or corners");
    BOOST_CHECK((v3d::brep::colorOf(*other, Domain::Point, { 0 }) == v3d::brep::UNPAINTED));
}

};  // namespace
