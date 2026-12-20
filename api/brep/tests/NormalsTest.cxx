/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::Assigned;
using v3d::brep::Attributes;
using v3d::brep::BRep;
using v3d::brep::Domain;
using v3d::brep::Index;
using v3d::brep::Type;

/**
 * Whether two normals are the same within what setNormals() keeps, less a little for rounding.
 **/
bool same(const glm::vec3& one, const glm::vec3& other) {
    return glm::dot(glm::normalize(one), glm::normalize(other)) >= v3d::brep::SAME_NORMAL - 1.0e-5F;
}

/**
 * Check that every corner of a mesh is lit by the normal given for it.
 **/
void litBy(const BRep& mesh, const std::vector<glm::vec3>& normals) {
    const std::vector<glm::vec3> lit = v3d::brep::cornerNormals(mesh);
    BOOST_REQUIRE_EQUAL(lit.size(), normals.size());
    for (Index corner = 0; corner < lit.size(); corner++) {
        BOOST_CHECK_MESSAGE(same(lit[corner], normals[corner]), "corner " + std::to_string(corner) + " is lit another way");
    }
}

/**
 * The normal of each corner's face, indexed by half edge.
 **/
std::vector<glm::vec3> faceNormals(const BRep& mesh) {
    std::vector<glm::vec3> normals;
    normals.reserve(mesh.edgeCount());
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        normals.push_back(mesh.face(mesh.edge(corner)->face())->normal());
    }
    return normals;
}

/**
 * A normal at each corner of a cube pointing out through its vertex, as a smooth cube has.
 **/
std::vector<glm::vec3> roundNormals(const BRep& mesh) {
    std::vector<glm::vec3> normals;
    normals.reserve(mesh.edgeCount());
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        normals.push_back(glm::normalize(mesh.vertex(mesh.edge(corner)->vertex())->point()));
    }
    return normals;
}

/**
 * A normal at each corner that no flag derives: its face's normal pushed a different way at
 * every corner, some of them past the plane of the face.
 **/
std::vector<glm::vec3> scatteredNormals(const BRep& mesh) {
    std::vector<glm::vec3> normals;
    normals.reserve(mesh.edgeCount());
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        const auto at = static_cast<float>(corner);
        const glm::vec3 push(std::sin(at * 1.7F), std::cos(at * 2.3F), std::sin((at * 0.9F) + 1.0F));
        normals.push_back(glm::normalize(mesh.face(mesh.edge(corner)->face())->normal() + push * 1.4F));
    }
    return normals;
}

bool changed(const Assigned& assigned) {
    return assigned.has_value() && *assigned;
}

/**
 * Two faces meeting at the origin along the x axis: a triangle with an angle of 45 degrees
 * there, and a square with one of 90.
 **/
boost::shared_ptr<BRep> uneven() {
    const glm::vec3 origin(0.0F);
    const glm::vec3 along(1.0F, 0.0F, 0.0F);
    const auto built = v3d::brep::build::mesh(v3d::brep::build::Polygons::of({
        { origin, along, glm::vec3(1.0F, 1.0F, 0.0F) },
        { along, origin, glm::vec3(0.0F, 0.0F, 1.0F), glm::vec3(1.0F, 0.0F, 1.0F) },
    }), v3d::brep::build::Options{});
    BOOST_REQUIRE(built.has_value());
    return built->mesh;
}

BOOST_AUTO_TEST_CASE(normals_weight_each_face_by_its_angle_test) {
    // the square's 90 degrees count twice the triangle's 45, where a plain sum counts them alike
    const boost::shared_ptr<BRep> mesh = uneven();
    BOOST_REQUIRE(changed(v3d::brep::setFlat(*mesh, { 0, 1 }, false)));
    const glm::vec3 triangle = mesh->face(0)->normal();
    const glm::vec3 square = mesh->face(1)->normal();
    const glm::vec3 weighted = glm::normalize((triangle * 0.25F) + (square * 0.5F));
    const glm::vec3 plain = glm::normalize(triangle + square);

    const std::vector<glm::vec3> lit = v3d::brep::cornerNormals(*mesh);
    const v3d::brep::Triangles vertex = v3d::brep::triangulate(*mesh, v3d::brep::Normals::Vertex);
    std::size_t found = 0;
    for (Index corner = 0; corner < mesh->edgeCount(); corner++) {
        if (mesh->vertex(mesh->edge(corner)->vertex())->point() == glm::vec3(0.0F)) {
            BOOST_CHECK_SMALL(glm::distance(lit[corner], weighted), 0.0001F);
            BOOST_CHECK_GT(glm::distance(lit[corner], plain), 0.01F);
            found++;
        }
    }
    BOOST_CHECK_EQUAL(found, 2U);
    for (std::size_t copy = 0; copy < vertex.positions.size(); copy++) {
        if (vertex.positions[copy] == glm::vec3(0.0F)) {
            BOOST_CHECK_SMALL(glm::distance(vertex.normals[copy], weighted), 0.0001F);
        }
    }
}

BOOST_AUTO_TEST_CASE(set_normals_of_each_face_leaves_it_flat_test) {
    // a mesh with no flat attribute is flat already, so its faces' own normals change nothing
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    const Assigned assigned = v3d::brep::setNormals(*cube, faceNormals(*cube));
    BOOST_REQUIRE(assigned.has_value());
    BOOST_CHECK(!*assigned);
    BOOST_CHECK(cube->attributes().find(Attributes::FLAT) == nullptr);
    BOOST_CHECK(cube->attributes().find(Attributes::SHARP) == nullptr);
    BOOST_CHECK(cube->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
}

BOOST_AUTO_TEST_CASE(set_normals_of_a_round_cube_makes_it_smooth_test) {
    // three faces meet square at each vertex, so their average points out through it
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    const std::vector<glm::vec3> normals = roundNormals(*cube);
    BOOST_CHECK(changed(v3d::brep::setNormals(*cube, normals)));
    const std::vector<bool>* flat = cube->attributes().values<bool>(Attributes::FLAT);
    BOOST_REQUIRE(flat != nullptr);
    BOOST_CHECK(std::find(flat->begin(), flat->end(), true) == flat->end());
    BOOST_CHECK(cube->attributes().find(Attributes::SHARP) == nullptr);
    BOOST_CHECK(cube->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    litBy(*cube, normals);
}

BOOST_AUTO_TEST_CASE(set_normals_finds_the_flags_that_derive_them_test) {
    // normals a set of flags derives come back through flags alone, with no custom normal
    const boost::shared_ptr<BRep> flagged = v3d::brep::cube();
    BOOST_REQUIRE(changed(v3d::brep::setFlat(*flagged, { 1, 2, 3, 4, 5 }, false)));
    const std::vector<Index> top = v3d::brep::faceLoop(*flagged, 2);
    BOOST_REQUIRE(changed(v3d::brep::setSharp(*flagged, { flagged->edge(top[0])->fullEdge(), flagged->edge(top[1])->fullEdge() }, true)));
    const std::vector<glm::vec3> normals = v3d::brep::cornerNormals(*flagged);

    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    BOOST_CHECK(changed(v3d::brep::setNormals(*cube, normals)));
    BOOST_CHECK(cube->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    const std::vector<bool>* flat = cube->attributes().values<bool>(Attributes::FLAT);
    BOOST_REQUIRE(flat != nullptr);
    BOOST_CHECK((*flat)[0]);
    litBy(*cube, normals);
}

BOOST_AUTO_TEST_CASE(set_normals_makes_an_edge_sharp_where_they_part_test) {
    // two faces meet at each point of an open cylinder's rim, so a sharp edge between two walls
    // splits the normals at both its ends, and only that edge is found sharp
    const boost::shared_ptr<BRep> flagged = v3d::brep::cylinder();
    std::vector<Index> walls(flagged->faceCount());
    for (Index face = 0; face < walls.size(); face++) {
        walls[face] = face;
    }
    BOOST_REQUIRE(changed(v3d::brep::setFlat(*flagged, walls, false)));
    Index shared = v3d::brep::INVALID_ID;
    for (const Index edge : v3d::brep::faceLoop(*flagged, 0)) {
        const Index pair = flagged->edge(edge)->pair();
        if (pair != v3d::brep::INVALID_ID && flagged->edge(pair)->face() == 1) {
            shared = flagged->edge(edge)->fullEdge();
        }
    }
    BOOST_REQUIRE(shared != v3d::brep::INVALID_ID);
    BOOST_REQUIRE(changed(v3d::brep::setSharp(*flagged, { shared }, true)));
    const std::vector<glm::vec3> normals = v3d::brep::cornerNormals(*flagged);

    const boost::shared_ptr<BRep> cylinder = v3d::brep::cylinder();
    BOOST_CHECK(changed(v3d::brep::setNormals(*cylinder, normals)));
    const std::vector<bool>* sharp = cylinder->attributes().values<bool>(Attributes::SHARP);
    BOOST_REQUIRE(sharp != nullptr);
    for (Index edge = 0; edge < sharp->size(); edge++) {
        BOOST_CHECK_EQUAL((*sharp)[edge], edge == shared);
    }
    BOOST_CHECK(cylinder->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    litBy(*cylinder, normals);
}

BOOST_AUTO_TEST_CASE(set_normals_keeps_what_no_flag_derives_test) {
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    const std::vector<glm::vec3> normals = scatteredNormals(*cube);
    BOOST_CHECK(changed(v3d::brep::setNormals(*cube, normals)));
    const std::vector<glm::vec2>* custom = cube->attributes().values<glm::vec2>(Attributes::CUSTOM_NORMAL);
    BOOST_REQUIRE(custom != nullptr);
    BOOST_CHECK_EQUAL(custom->size(), cube->edgeCount());
    BOOST_CHECK(cube->attributes().find(Attributes::CUSTOM_NORMAL)->domain == Domain::Corner);
    litBy(*cube, normals);

    // the same normals again change nothing, and normals the flags derive take the layer away
    BOOST_CHECK(!*v3d::brep::setNormals(*cube, normals));
    BOOST_CHECK(changed(v3d::brep::setNormals(*cube, faceNormals(*cube))));
    BOOST_CHECK(cube->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    litBy(*cube, faceNormals(*cube));
}

BOOST_AUTO_TEST_CASE(set_normals_keeps_a_normal_on_a_smooth_corner_test) {
    // every corner at one vertex of a round cube leans the same way, so the vertex stays one
    // smooth fan and its corners hold the lean as a custom normal
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    std::vector<glm::vec3> normals = roundNormals(*cube);
    const Index leaning = cube->edge(0)->vertex();
    const glm::quat lean = glm::angleAxis(0.6F, glm::vec3(0.0F, 1.0F, 0.0F));
    for (Index corner = 0; corner < cube->edgeCount(); corner++) {
        if (cube->edge(corner)->vertex() == leaning) {
            normals[corner] = lean * normals[corner];
        }
    }
    BOOST_CHECK(changed(v3d::brep::setNormals(*cube, normals)));
    BOOST_CHECK(cube->attributes().find(Attributes::SHARP) == nullptr);
    const std::vector<glm::vec2>& custom = *cube->attributes().values<glm::vec2>(Attributes::CUSTOM_NORMAL);
    for (Index corner = 0; corner < cube->edgeCount(); corner++) {
        BOOST_CHECK_EQUAL(custom[corner] != glm::vec2(0.0F), cube->edge(corner)->vertex() == leaning);
    }
    litBy(*cube, normals);
}

BOOST_AUTO_TEST_CASE(a_custom_normal_turns_with_its_mesh_test) {
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    const std::vector<glm::vec3> normals = scatteredNormals(*cube);
    BOOST_REQUIRE(changed(v3d::brep::setNormals(*cube, normals)));

    const glm::quat turn = glm::angleAxis(1.1F, glm::normalize(glm::vec3(1.0F, 2.0F, 0.5F)));
    for (Index vertex = 0; vertex < cube->vertexCount(); vertex++) {
        cube->vertex(vertex)->point(turn * cube->vertex(vertex)->point());
    }
    for (Index face = 0; face < cube->faceCount(); face++) {
        cube->face(face)->normal(turn * cube->face(face)->normal());
    }
    cube->touch();
    std::vector<glm::vec3> turned;
    turned.reserve(normals.size());
    for (const glm::vec3& normal : normals) {
        turned.push_back(turn * normal);
    }
    litBy(*cube, turned);
}

BOOST_AUTO_TEST_CASE(set_normals_takes_a_missing_normal_as_derived_test) {
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    std::vector<glm::vec3> normals = roundNormals(*cube);
    const std::vector<glm::vec3> whole = normals;
    normals[0] = glm::vec3(0.0F);
    normals[5] = glm::vec3(std::numeric_limits<float>::quiet_NaN());
    BOOST_CHECK(changed(v3d::brep::setNormals(*cube, normals)));
    BOOST_CHECK(cube->attributes().find(Attributes::SHARP) == nullptr);
    BOOST_CHECK(cube->attributes().find(Attributes::CUSTOM_NORMAL) == nullptr);
    litBy(*cube, whole);
}

BOOST_AUTO_TEST_CASE(set_normals_refuses_what_it_cannot_use_test) {
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    const Assigned few = v3d::brep::setNormals(*cube, { glm::vec3(0.0F, 1.0F, 0.0F) });
    BOOST_REQUIRE(!few.has_value());
    BOOST_CHECK_NE(few.error().reason.find("normals for the mesh's 24 corners"), std::string::npos);

    BOOST_REQUIRE(cube->attributes().add(Attributes::FLAT, Domain::Face, Type::Int, cube->faceCount()).has_value());
    const Attributes before = cube->attributes();
    BOOST_CHECK(!v3d::brep::setNormals(*cube, roundNormals(*cube)).has_value());
    BOOST_CHECK(cube->attributes() == before);
}

};  // namespace
