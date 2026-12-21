/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/brep/Primitives.h>
#include <api/brep/Triangulation.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

/**
 * How a face should come out: how many triangles, and the area they cover together.
 **/
struct Expected {
    std::size_t triangles;
    float area;
};

/**
 * A mesh of one face in the z = 0 plane, facing +z. The points are given counter-clockwise
 * seen from +z, and the face is built clockwise, as every face is.
 **/
v3d::brep::BRep oneFace(std::vector<glm::vec3> counterClockwise) {
    std::reverse(counterClockwise.begin(), counterClockwise.end());
    return *v3d::brep::build::mesh(v3d::brep::build::Polygons::of({ counterClockwise }), v3d::brep::build::Options{}).value().mesh;
}

/**
 * The area of a triangle of the mesh's vertices, signed by which way it faces along +z: positive
 * when it winds counter-clockwise seen from +z.
 **/
float area(const v3d::brep::BRep& mesh, const std::array<v3d::brep::Index, 3>& triangle) {
    const glm::vec3 first = mesh.vertex(triangle[0])->point();
    const glm::vec3 second = mesh.vertex(triangle[1])->point();
    const glm::vec3 third = mesh.vertex(triangle[2])->point();
    return glm::cross(second - first, third - first).z * 0.5F;
}

/**
 * Every triangle winds counter-clockwise seen from outside, and together they cover the face's
 * area exactly, with no triangle facing the other way.
 **/
void covers(const v3d::brep::BRep& mesh, const Expected& expected) {
    const std::size_t triangles = expected.triangles;
    const float whole = expected.area;
    const std::vector<std::array<v3d::brep::Index, 3>> cut = v3d::brep::triangulateFace(mesh, 0);
    BOOST_REQUIRE_EQUAL(cut.size(), triangles);
    float total = 0.0F;
    for (const std::array<v3d::brep::Index, 3>& triangle : cut) {
        const float part = area(mesh, triangle);
        BOOST_CHECK_GT(part, 0.0F);
        total += part;
    }
    BOOST_CHECK_CLOSE(total, whole, 0.001F);
}

BOOST_AUTO_TEST_CASE(triangulate_quad_test) {
    covers(oneFace({ glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F),
        glm::vec3(0.0F, 1.0F, 0.0F) }), { .triangles = 2, .area = 2.0F });
}

BOOST_AUTO_TEST_CASE(triangulate_pentagon_test) {
    // a regular pentagon of radius one
    std::vector<glm::vec3> points;
    for (int corner = 0; corner < 5; corner++) {
        const float angle = 6.2831853F * static_cast<float>(corner) / 5.0F;
        points.emplace_back(std::cos(angle), std::sin(angle), 0.0F);
    }
    covers(oneFace(points), { .triangles = 3, .area = 2.3776413F });
}

BOOST_AUTO_TEST_CASE(triangulate_concave_face_test) {
    // an L of three unit squares, whose inner corner a fan from the first corner would cut
    // across, so a fan covers area outside the face and leaves part of it bare
    covers(oneFace({ glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F),
        glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 2.0F, 0.0F), glm::vec3(0.0F, 2.0F, 0.0F) }), { .triangles = 4, .area = 3.0F });

    // the same L started at its inner corner, where a fan's first triangle has no area
    covers(oneFace({ glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 2.0F, 0.0F), glm::vec3(0.0F, 2.0F, 0.0F),
        glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F) }), { .triangles = 4, .area = 3.0F });
}

BOOST_AUTO_TEST_CASE(triangulate_degenerate_face_test) {
    // a face whose points lie on a line has no ear, and is fanned rather than lost
    const v3d::brep::BRep line = oneFace({ glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F),
        glm::vec3(3.0F, 0.0F, 0.0F) });
    BOOST_CHECK_EQUAL(v3d::brep::triangulateFace(line, 0).size(), 2U);
}

/**
 * A polygon given by its points alone is cut in its own plane, whichever way that faces. An L
 * in the y = 1 plane, facing +y, is cut into triangles that face +y and cover it.
 **/
BOOST_AUTO_TEST_CASE(triangulate_polygon_test) {
    const std::vector<glm::vec3> points{ glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 2.0F), glm::vec3(1.0F, 1.0F, 2.0F),
        glm::vec3(1.0F, 1.0F, 1.0F), glm::vec3(2.0F, 1.0F, 1.0F), glm::vec3(2.0F, 1.0F, 0.0F) };
    const std::vector<std::array<std::size_t, 3>> cut = v3d::brep::triangulatePolygon(points);
    BOOST_REQUIRE_EQUAL(cut.size(), 4U);
    float total = 0.0F;
    for (const std::array<std::size_t, 3>& triangle : cut) {
        const glm::vec3 facing = glm::cross(points[triangle[1]] - points[triangle[0]], points[triangle[2]] - points[triangle[0]]);
        BOOST_CHECK_GT(facing.y, 0.0F);
        total += facing.y * 0.5F;
    }
    BOOST_CHECK_CLOSE(total, 3.0F, 0.001F);

    const std::vector<glm::vec3> line{ glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F), glm::vec3(3.0F, 0.0F, 0.0F) };
    BOOST_CHECK_EQUAL(v3d::brep::triangulatePolygon(line).size(), 2U);
    BOOST_CHECK(v3d::brep::triangulatePolygon(std::vector<glm::vec3>{ glm::vec3(0.0F), glm::vec3(1.0F) }).empty());
}

BOOST_AUTO_TEST_CASE(triangulate_flat_normals_test) {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const v3d::brep::Triangles flat = v3d::brep::triangulate(*cube, v3d::brep::Normals::Face);

    // six faces of two triangles, each face with its own four corners
    BOOST_CHECK_EQUAL(flat.indices.size(), 36U);
    BOOST_CHECK_EQUAL(flat.positions.size(), 24U);
    BOOST_REQUIRE_EQUAL(flat.normals.size(), flat.positions.size());

    // every triangle faces the way its normal does, outward, which is counter-clockwise
    for (std::size_t index = 0; index < flat.indices.size(); index += 3) {
        const glm::vec3 first = flat.positions[flat.indices[index]];
        const glm::vec3 second = flat.positions[flat.indices[index + 1]];
        const glm::vec3 third = flat.positions[flat.indices[index + 2]];
        const glm::vec3 facing = glm::normalize(glm::cross(second - first, third - first));
        BOOST_CHECK_SMALL(glm::distance(facing, flat.normals[flat.indices[index]]), 0.0001F);
        // outward from the cube's centre
        BOOST_CHECK_GT(glm::dot(facing, (first + second + third) / 3.0F), 0.0F);
    }
}

BOOST_AUTO_TEST_CASE(triangulate_smooth_normals_test) {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const v3d::brep::Triangles smooth = v3d::brep::triangulate(*cube, v3d::brep::Normals::Vertex);

    // each corner is lit by the three faces that meet there, which points it straight out from
    // the centre. A corner is copied only where the cube's texture coordinates split it
    BOOST_CHECK_GE(smooth.positions.size(), 8U);
    BOOST_CHECK_LT(smooth.positions.size(), 24U);
    BOOST_CHECK_EQUAL(smooth.indices.size(), 36U);
    BOOST_CHECK_EQUAL(smooth.uvs.size(), smooth.positions.size());
    for (std::size_t vertex = 0; vertex < smooth.positions.size(); vertex++) {
        BOOST_CHECK_SMALL(glm::distance(smooth.normals[vertex], glm::normalize(smooth.positions[vertex])), 0.0001F);
    }
}

BOOST_AUTO_TEST_CASE(triangulate_zero_normal_test) {
    // a face whose stored normal is zero, as an extrude's ring has, takes one from its points
    const v3d::brep::build::Polygons square = v3d::brep::build::Polygons::of(
        { { glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) } });
    v3d::brep::BRep mesh = *v3d::brep::build::mesh(square, v3d::brep::build::Options{}).value().mesh;
    mesh.face(0)->normal(glm::vec3(0.0F));
    const v3d::brep::Triangles flat = v3d::brep::triangulate(mesh, v3d::brep::Normals::Face);
    BOOST_REQUIRE(!flat.normals.empty());
    BOOST_CHECK_SMALL(glm::distance(flat.normals[0], glm::vec3(0.0F, 0.0F, 1.0F)), 0.0001F);
}

/**
 * A cylinder whose faces are all smooth, as a command sets them.
 **/
boost::shared_ptr<v3d::brep::BRep> smoothCylinder() {
    const boost::shared_ptr<v3d::brep::BRep> cylinder = v3d::brep::cylinder();
    BOOST_REQUIRE(cylinder->attributes().add(v3d::brep::Attributes::FLAT, v3d::brep::Domain::Face, v3d::brep::Type::Bool,
        cylinder->faceCount()).has_value());
    return cylinder;
}

/**
 * The half edge of one face whose pair is in the face after it.
 **/
v3d::brep::Index sharedWithNext(const v3d::brep::BRep& mesh, v3d::brep::Index face) {
    const v3d::brep::Index other = face + 1;
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, face)) {
        const v3d::brep::Index pair = mesh.edge(edge)->pair();
        if (pair != v3d::brep::INVALID_ID && mesh.edge(pair)->face() == other) {
            return edge;
        }
    }
    BOOST_FAIL("the faces share no edge");
    return v3d::brep::INVALID_ID;
}

/**
 * The normals the copies of a point carry, each once.
 **/
std::vector<glm::vec3> normalsAt(const v3d::brep::Triangles& triangles, const glm::vec3& point) {
    std::vector<glm::vec3> found;
    for (std::size_t copy = 0; copy < triangles.positions.size(); copy++) {
        if (triangles.positions[copy] != point) {
            continue;
        }
        const glm::vec3 normal = triangles.normals[copy];
        const auto same = [&normal](const glm::vec3& seen) { return glm::distance(seen, normal) < 0.0001F; };
        if (std::none_of(found.begin(), found.end(), same)) {
            found.push_back(normal);
        }
    }
    return found;
}

BOOST_AUTO_TEST_CASE(triangulate_stored_normals_of_flat_faces_test) {
    // a mesh with no flat attribute has every face flat, so it is lit as face normals light it
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const v3d::brep::Triangles stored = v3d::brep::triangulate(*cube, v3d::brep::Normals::Stored);
    const v3d::brep::Triangles faces = v3d::brep::triangulate(*cube, v3d::brep::Normals::Face);
    BOOST_CHECK(stored.positions == faces.positions);
    BOOST_CHECK(stored.normals == faces.normals);
    BOOST_CHECK(stored.indices == faces.indices);
}

BOOST_AUTO_TEST_CASE(triangulate_stored_normals_of_smooth_faces_test) {
    // a smooth cylinder is lit straight out from its axis at every corner. Its sixteen points
    // are copied only at the seam of its texture, where u runs from 0 back to 1
    const boost::shared_ptr<v3d::brep::BRep> cylinder = smoothCylinder();
    const v3d::brep::Triangles stored = v3d::brep::triangulate(*cylinder, v3d::brep::Normals::Stored);
    BOOST_CHECK_EQUAL(stored.positions.size(), 18U);
    BOOST_REQUIRE_EQUAL(stored.uvs.size(), stored.positions.size());
    BOOST_CHECK(stored.colors.empty());
    for (std::size_t copy = 0; copy < stored.positions.size(); copy++) {
        const glm::vec3 point = stored.positions[copy];
        const glm::vec3 outward = glm::normalize(glm::vec3(point.x, 0.0F, point.z));
        BOOST_CHECK_SMALL(glm::distance(stored.normals[copy], outward), 0.0001F);
    }
}

BOOST_AUTO_TEST_CASE(triangulate_stored_normals_split_at_a_sharp_edge_test) {
    // a sharp edge between the first two walls lights each of them by its own normal along it
    const boost::shared_ptr<v3d::brep::BRep> cylinder = smoothCylinder();
    const v3d::brep::Index edge = sharedWithNext(*cylinder, 0);
    BOOST_REQUIRE(cylinder->attributes().add(v3d::brep::Attributes::SHARP, v3d::brep::Domain::Edge, v3d::brep::Type::Bool,
        cylinder->fullEdgeCount()).has_value());
    (*cylinder->attributes().values<bool>(v3d::brep::Attributes::SHARP))[cylinder->edge(edge)->fullEdge()] = true;

    const v3d::brep::Triangles stored = v3d::brep::triangulate(*cylinder, v3d::brep::Normals::Stored);
    const std::vector<glm::vec3> split = normalsAt(stored, cylinder->vertex(cylinder->edge(edge)->vertex())->point());
    BOOST_REQUIRE_EQUAL(split.size(), 2U);
    for (const v3d::brep::Index face : { 0U, 1U }) {
        const glm::vec3 own = cylinder->face(face)->normal();
        BOOST_CHECK(std::any_of(split.begin(), split.end(), [&](const glm::vec3& normal) { return glm::distance(normal, own) < 0.0001F; }));
    }

    // a corner away from the sharp edge is still smooth
    const v3d::brep::Index away = sharedWithNext(*cylinder, 3);
    BOOST_CHECK_EQUAL(normalsAt(stored, cylinder->vertex(cylinder->edge(away)->vertex())->point()).size(), 1U);
}

BOOST_AUTO_TEST_CASE(triangulate_stored_normals_stop_at_a_flat_face_test) {
    // a flat wall keeps its own normal, and the smooth wall beside it leaves it out of its
    // average. The walls' shared edge ends at a point of the rim, where only those two meet
    const boost::shared_ptr<v3d::brep::BRep> cylinder = smoothCylinder();
    (*cylinder->attributes().values<bool>(v3d::brep::Attributes::FLAT))[0] = true;
    const v3d::brep::Index edge = sharedWithNext(*cylinder, 0);
    const v3d::brep::Triangles stored = v3d::brep::triangulate(*cylinder, v3d::brep::Normals::Stored);
    const std::vector<glm::vec3> split = normalsAt(stored, cylinder->vertex(cylinder->edge(edge)->vertex())->point());
    BOOST_REQUIRE_EQUAL(split.size(), 2U);
    const glm::vec3 flat = cylinder->face(0)->normal();
    const glm::vec3 smooth = cylinder->face(1)->normal();
    BOOST_CHECK(std::any_of(split.begin(), split.end(), [&](const glm::vec3& normal) { return glm::distance(normal, flat) < 0.0001F; }));
    BOOST_CHECK(std::any_of(split.begin(), split.end(), [&](const glm::vec3& normal) { return glm::distance(normal, smooth) < 0.0001F; }));
}

BOOST_AUTO_TEST_CASE(triangulate_carries_uvs_and_colours_test) {
    // the plane's corners each carry their texture coordinate, and a colour on its points
    const boost::shared_ptr<v3d::brep::BRep> plane = v3d::brep::plane();
    BOOST_REQUIRE(plane->attributes().add("tint", v3d::brep::Domain::Point, v3d::brep::Type::Color, plane->vertexCount()).has_value());
    std::vector<glm::vec4>& tint = *plane->attributes().values<glm::vec4>("tint");
    for (v3d::brep::Index point = 0; point < plane->vertexCount(); point++) {
        tint[point] = glm::vec4(plane->vertex(point)->point(), 1.0F);
    }
    const std::vector<glm::vec2>& uvs = *plane->attributes().values<glm::vec2>(v3d::brep::Attributes::UV);

    const v3d::brep::Triangles stored = v3d::brep::triangulate(*plane, v3d::brep::Normals::Stored);
    BOOST_CHECK_EQUAL(stored.positions.size(), 4U);
    BOOST_REQUIRE_EQUAL(stored.uvs.size(), 4U);
    BOOST_REQUIRE_EQUAL(stored.colors.size(), 4U);
    for (std::size_t copy = 0; copy < stored.positions.size(); copy++) {
        BOOST_CHECK((stored.colors[copy] == glm::vec4(stored.positions[copy], 1.0F)));
        // the corner at this point has this texture coordinate
        bool found = false;
        for (v3d::brep::Index edge = 0; edge < plane->edgeCount(); edge++) {
            if (plane->vertex(plane->edge(edge)->vertex())->point() == stored.positions[copy]) {
                found = uvs[edge] == stored.uvs[copy];
            }
        }
        BOOST_CHECK(found);
    }
}

};  // namespace
