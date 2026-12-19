/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Operations.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

/**
 * The reason a check gave, or nothing when it passed.
 **/
std::string reason(const std::expected<void, v3d::type::Failure>& checked) {
    return checked ? std::string() : checked.error().reason;
}

/**
 * Make a mesh hold what build::mesh() makes of faces, each its points in loop order.
 **/
void faces(v3d::brep::BRep* mesh, const std::vector<std::vector<glm::vec3>>& loops) {
    const std::expected<v3d::brep::build::Built, v3d::type::Failure> made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(loops), v3d::brep::build::Options{});
    BOOST_REQUIRE(made.has_value());
    mesh->restore(made->mesh->snapshot());
}

/**
 * A unit cube from the origin to (1, 1, 1), each face wound clockwise seen from outside, so
 * every half edge finds its pair. Faces 0 to 5 are bottom, top, front (y = 0), back, left
 * (x = 0) and right.
 **/
void cube(v3d::brep::BRep* mesh) {
    const glm::vec3 origin(0.0F, 0.0F, 0.0F);
    const glm::vec3 x(1.0F, 0.0F, 0.0F);
    const glm::vec3 y(0.0F, 1.0F, 0.0F);
    const glm::vec3 z(0.0F, 0.0F, 1.0F);
    faces(mesh, { { origin, x, x + y, y }, { z, y + z, x + y + z, x + z }, { origin, z, x + z, x }, { y, x + y, x + y + z, y + z },
        { origin, y, y + z, z }, { x, x + z, x + y + z, x + y } });
}

/**
 * Whether two snapshots hold the same mesh, index for index: every vertex's point, every half
 * edge's four references and every face's normal and edge.
 **/
/**
 * Why an operation refused, or nothing when it did not.
 **/
template <typename T>
std::string refusal(const std::expected<T, v3d::type::Failure>& result) {
    return result ? std::string() : result.error().reason;
}

bool same(const v3d::brep::BRep::Snapshot& left, const v3d::brep::BRep::Snapshot& right) {
    if (left.vertices.size() != right.vertices.size() || left.edges.size() != right.edges.size() ||
        left.faces.size() != right.faces.size()) {
        return false;
    }
    for (std::size_t index = 0; index < left.vertices.size(); index++) {
        if (left.vertices[index].point() != right.vertices[index].point()) {
            return false;
        }
    }
    for (std::size_t index = 0; index < left.edges.size(); index++) {
        const v3d::brep::HalfEdge& one = left.edges[index];
        const v3d::brep::HalfEdge& other = right.edges[index];
        if (one.vertex() != other.vertex() || one.face() != other.face() || one.pair() != other.pair() ||
            one.next() != other.next()) {
            return false;
        }
    }
    for (std::size_t index = 0; index < left.faces.size(); index++) {
        if (left.faces[index].normal() != right.faces[index].normal() || left.faces[index].edge() != right.faces[index].edge()) {
            return false;
        }
    }
    return true;
}

/**
 * Whether the mesh passes the strict check, reporting why when it does not.
 **/
void sound(const v3d::brep::BRep& mesh) {
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "");
}

BOOST_AUTO_TEST_CASE(brep_snapshot_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();

    // a restore puts back every array whole, including what was appended since
    mesh.vertex(0)->point(glm::vec3(5.0F));
    const v3d::brep::Index appended = mesh.addVertex(v3d::brep::Vertex(glm::vec3(3.0F, 0.0F, 0.0F)));
    v3d::brep::HalfEdge alone(appended);
    alone.next(mesh.addEdge(alone));
    mesh.addFace(v3d::brep::Face(glm::vec3(0.0F, 0.0F, 1.0F), alone.next()));
    BOOST_CHECK(!same(mesh.snapshot(), before));
    mesh.restore(before);
    BOOST_CHECK(same(mesh.snapshot(), before));
    BOOST_CHECK_EQUAL(mesh.faceCount(), 6U);
}

BOOST_AUTO_TEST_CASE(brep_split_edge_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    const v3d::brep::Index pair = mesh.edge(0)->pair();
    const v3d::brep::Index face = mesh.edge(0)->face();
    const v3d::brep::Index other = mesh.edge(pair)->face();
    const std::optional<v3d::brep::Segment> span = v3d::brep::loopSegment(mesh, v3d::brep::faceLoop(mesh, face), 0);
    BOOST_REQUIRE(span.has_value());
    const glm::vec3 halfway = span.has_value() ? (span->from + span->to) * 0.5F : glm::vec3(0.0F);

    const std::expected<v3d::brep::Index, v3d::type::Failure> middle = v3d::brep::splitEdge(mesh, 0);
    BOOST_REQUIRE(middle);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 9U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 26U);
    BOOST_CHECK_SMALL(glm::distance(mesh.vertex(*middle)->point(), halfway), 0.0001F);

    // the half edge keeps its index and ends at the new vertex, and both faces gain a corner
    BOOST_CHECK_EQUAL(mesh.edge(0)->vertex(), *middle);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, face).size(), 5U);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, other).size(), 5U);
    BOOST_CHECK_EQUAL(v3d::brep::facesAround(mesh, *middle).size(), 2U);

    // the old arrays come back index for index
    const v3d::brep::BRep::Snapshot after = mesh.snapshot();
    mesh.restore(before);
    BOOST_CHECK(same(mesh.snapshot(), before));
    mesh.restore(after);
    BOOST_CHECK(same(mesh.snapshot(), after));

    BOOST_CHECK_EQUAL(refusal(v3d::brep::splitEdge(mesh, 400)), "the mesh holds no half edge 400");
}

BOOST_AUTO_TEST_CASE(brep_split_boundary_edge_test) {
    // an edge on an open boundary has no pair, so only its one half is split
    v3d::brep::BRep mesh;
    faces(&mesh, { { glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) } });
    const std::expected<v3d::brep::Index, v3d::type::Failure> middle = v3d::brep::splitEdge(mesh, 2);
    BOOST_REQUIRE(middle);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 5U);
    BOOST_CHECK_EQUAL(mesh.edge(4)->pair(), v3d::brep::INVALID_ID);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, 0).size(), 5U);
}

BOOST_AUTO_TEST_CASE(brep_split_face_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    // the bottom face, between its corner at the origin and the one across from it
    const v3d::brep::Index first = 0;
    v3d::brep::Index second = v3d::brep::INVALID_ID;
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        if (mesh.vertex(id)->point() == glm::vec3(1.0F, 1.0F, 0.0F)) {
            second = id;
        }
    }
    const glm::vec3 normal = mesh.face(0)->normal();

    const std::expected<v3d::brep::Index, v3d::type::Failure> added = v3d::brep::splitFace(mesh, 0, first, second);
    BOOST_REQUIRE(added);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 7U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 26U);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, 0).size(), 3U);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, *added).size(), 3U);

    // both halves keep the face's winding, so both point the way it did
    BOOST_CHECK_SMALL(glm::distance(mesh.face(0)->normal(), normal), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(mesh.face(*added)->normal(), normal), 0.0001F);

    const v3d::brep::BRep::Snapshot after = mesh.snapshot();
    mesh.restore(before);
    BOOST_CHECK(same(mesh.snapshot(), before));
    mesh.restore(after);
    BOOST_CHECK(same(mesh.snapshot(), after));
}

BOOST_AUTO_TEST_CASE(brep_split_face_refused_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    v3d::brep::Index along = v3d::brep::INVALID_ID;
    v3d::brep::Index above = v3d::brep::INVALID_ID;
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        if (mesh.vertex(id)->point() == glm::vec3(1.0F, 0.0F, 0.0F)) {
            along = id;
        }
        if (mesh.vertex(id)->point() == glm::vec3(0.0F, 0.0F, 1.0F)) {
            above = id;
        }
    }

    // corners next to each other are already joined, a corner cannot be joined to itself, and
    // a vertex that is not a corner of the face cannot be joined at all
    BOOST_CHECK_EQUAL(refusal(v3d::brep::splitFace(mesh, 0, 0, along)),
        "vertices 0 and " + std::to_string(along) + " are next to each other on face 0");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::splitFace(mesh, 0, 0, 0)), "a face is split between two corners, and vertex 0 was given twice");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::splitFace(mesh, 0, 0, above)), "vertex " + std::to_string(above) + " is not a corner of face 0");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::splitFace(mesh, 9, 0, along)), "the mesh holds no face 9");
    BOOST_CHECK(same(mesh.snapshot(), before));
}

/**
 * Restore the arrays from before an operation and then from after it, and check that each comes
 * back index for index.
 **/
void restores(v3d::brep::BRep* mesh, const v3d::brep::BRep::Snapshot& before) {
    const v3d::brep::BRep::Snapshot after = mesh->snapshot();
    mesh->restore(before);
    BOOST_CHECK(same(mesh->snapshot(), before));
    mesh->restore(after);
    BOOST_CHECK(same(mesh->snapshot(), after));
}

BOOST_AUTO_TEST_CASE(brep_extrude_face_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();

    const std::vector<v3d::brep::Index> ring = v3d::brep::extrudeFaces(mesh, {1}).value_or(std::vector<v3d::brep::Index>{});
    sound(mesh);
    BOOST_CHECK_EQUAL(ring.size(), 4U);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 12U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 40U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 10U);
    restores(&mesh, before);

    // the top keeps its index and now uses only the copies
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 1)) {
        BOOST_CHECK_GE(mesh.edge(edge)->vertex(), 8U);
    }

    // pulled up, the ring's quads are walls whose normals point away from the cube, so the ring
    // is wound the way the faces around it are
    std::vector<v3d::brep::Index> copies;
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 1)) {
        copies.push_back(mesh.edge(edge)->vertex());
    }
    for (const v3d::brep::Index copy : copies) {
        mesh.vertex(copy)->point(mesh.vertex(copy)->point() + glm::vec3(0.0F, 0.0F, 1.0F));
    }
    sound(mesh);
    for (const v3d::brep::Index quad : ring) {
        const glm::vec3 normal = v3d::brep::newellNormal(mesh, quad);
        BOOST_CHECK_SMALL(normal.z, 0.0001F);
        BOOST_CHECK_GT(glm::dot(normal, v3d::brep::center(mesh, quad) - glm::vec3(0.5F, 0.5F, 1.5F)), 0.0F);
    }
    BOOST_CHECK_SMALL(glm::distance(v3d::brep::newellNormal(mesh, 1), glm::vec3(0.0F, 0.0F, 1.0F)), 0.0001F);
}

BOOST_AUTO_TEST_CASE(brep_extrude_region_test) {
    // the bottom and the front share an edge, so they extrude as one region with a ring of six
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    const std::vector<v3d::brep::Index> ring = v3d::brep::extrudeFaces(mesh, {0, 2}).value_or(std::vector<v3d::brep::Index>{});
    sound(mesh);
    BOOST_CHECK_EQUAL(ring.size(), 6U);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 14U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 12U);

    // the edge between them still joins them
    bool joined = false;
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 0)) {
        joined = joined || mesh.edge(mesh.edge(edge)->pair())->face() == 2;
    }
    BOOST_CHECK(joined);
    restores(&mesh, before);

    // the bottom and the top share nothing, so they are two regions with a ring each
    mesh.restore(before);
    const std::vector<v3d::brep::Index> apart = v3d::brep::extrudeFaces(mesh, {0, 1}).value_or(std::vector<v3d::brep::Index>{});
    sound(mesh);
    BOOST_CHECK_EQUAL(apart.size(), 8U);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 16U);
}

BOOST_AUTO_TEST_CASE(brep_extrude_open_face_test) {
    // a face alone has no faces beside it, so the ring's lower edges are a new boundary
    v3d::brep::BRep mesh;
    faces(&mesh, { { glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) } });
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    const std::expected<std::vector<v3d::brep::Index>, v3d::type::Failure> ring = v3d::brep::extrudeFaces(mesh, {0});
    BOOST_REQUIRE(ring);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 8U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 20U);
    std::size_t open = 0;
    for (v3d::brep::Index edge = 0; edge < mesh.edgeCount(); edge++) {
        open += mesh.edge(edge)->pair() == v3d::brep::INVALID_ID ? 1 : 0;
    }
    BOOST_CHECK_EQUAL(open, 4U);
    restores(&mesh, before);
}

BOOST_AUTO_TEST_CASE(brep_inset_face_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    const std::vector<v3d::brep::Index> ring = v3d::brep::insetFaces(mesh, {1}, 0.25F).value_or(std::vector<v3d::brep::Index>{});
    BOOST_CHECK_EQUAL(ring.size(), 4U);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 12U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 10U);

    // each corner of the top moved a quarter of the way to its centre, and the ring lies in the
    // top's plane, facing the way it does
    const glm::vec3 middle(0.5F, 0.5F, 1.0F);
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 1)) {
        BOOST_CHECK_SMALL(glm::distance(mesh.vertex(mesh.edge(edge)->vertex())->point(), middle) - (0.75F * glm::length(glm::vec3(0.5F, 0.5F, 0.0F))),
            0.0001F);
    }
    for (const v3d::brep::Index quad : ring) {
        BOOST_CHECK_SMALL(glm::distance(mesh.face(quad)->normal(), glm::vec3(0.0F, 0.0F, 1.0F)), 0.0001F);
    }
    restores(&mesh, before);
}

BOOST_AUTO_TEST_CASE(brep_inset_adjacent_faces_test) {
    // each face is inset alone, so the edge the two share stays between their rings
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    BOOST_REQUIRE(v3d::brep::insetFaces(mesh, {0, 2}, 0.25F));
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 16U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 56U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 14U);
    restores(&mesh, before);
}

/**
 * The index of a mesh's vertex at a point.
 **/
v3d::brep::Index at(const v3d::brep::BRep& mesh, const glm::vec3& point) {
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        if (glm::distance(mesh.vertex(id)->point(), point) < 0.0001F) {
            return id;
        }
    }
    return v3d::brep::INVALID_ID;
}

BOOST_AUTO_TEST_CASE(brep_merge_edge_test) {
    // the two ends of the cube's edge along x from the origin become one at its middle, and the
    // bottom and the front, which shared the edge, become triangles
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    const v3d::brep::Index end = at(mesh, glm::vec3(1.0F, 0.0F, 0.0F));

    const std::expected<v3d::brep::Index, v3d::type::Failure> merged = v3d::brep::mergeVertices(mesh, {0, end});
    BOOST_REQUIRE(merged);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 7U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 22U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 6U);
    BOOST_CHECK_SMALL(glm::distance(mesh.vertex(merged.value_or(0))->point(), glm::vec3(0.5F, 0.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, 0).size(), 3U);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, 2).size(), 3U);
    BOOST_CHECK_EQUAL(v3d::brep::facesAround(mesh, merged.value_or(0)).size(), 4U);
    BOOST_CHECK_SMALL(glm::distance(mesh.face(0)->normal(), glm::vec3(0.0F, 0.0F, -1.0F)), 0.0001F);
    restores(&mesh, before);
}

BOOST_AUTO_TEST_CASE(brep_merge_face_test) {
    // the top's four corners become one, so the top goes and the cube becomes a pyramid, with
    // the faces after the top renumbered down by one
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    std::vector<v3d::brep::Index> corners;
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 1)) {
        corners.push_back(mesh.edge(edge)->vertex());
    }

    const std::expected<v3d::brep::Index, v3d::type::Failure> merged = v3d::brep::mergeVertices(mesh, corners);
    BOOST_REQUIRE(merged);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 5U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 16U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 5U);
    BOOST_CHECK_SMALL(glm::distance(mesh.vertex(merged.value_or(0))->point(), glm::vec3(0.5F, 0.5F, 1.0F)), 0.0001F);
    BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, 0).size(), 4U);
    for (v3d::brep::Index face = 1; face < mesh.faceCount(); face++) {
        BOOST_CHECK_EQUAL(v3d::brep::faceLoop(mesh, face).size(), 3U);
    }
    // the front, once face 2, is face 1, and still faces the way it did
    BOOST_CHECK_SMALL(mesh.face(1)->normal().x, 0.0001F);
    BOOST_CHECK_LT(mesh.face(1)->normal().y, 0.0F);
    restores(&mesh, before);
}

BOOST_AUTO_TEST_CASE(brep_merge_weld_test) {
    // two quads a gap apart, merged across the gap at both ends, share the edge between them
    v3d::brep::BRep mesh;
    faces(&mesh, { { glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) },
        { glm::vec3(1.5F, 0.0F, 0.0F), glm::vec3(1.5F, 1.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F) } });
    BOOST_REQUIRE(v3d::brep::mergeVertices(mesh, {at(mesh, glm::vec3(1.0F, 0.0F, 0.0F)), at(mesh, glm::vec3(1.5F, 0.0F, 0.0F))}));
    BOOST_REQUIRE(v3d::brep::mergeVertices(mesh, {at(mesh, glm::vec3(1.0F, 1.0F, 0.0F)), at(mesh, glm::vec3(1.5F, 1.0F, 0.0F))}));
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 6U);
    std::size_t paired = 0;
    for (v3d::brep::Index edge = 0; edge < mesh.edgeCount(); edge++) {
        paired += mesh.edge(edge)->pair() == v3d::brep::INVALID_ID ? 0 : 1;
    }
    BOOST_CHECK_EQUAL(paired, 2U);
}

BOOST_AUTO_TEST_CASE(brep_merge_refused_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();

    // the bottom's opposite corners: the bottom would meet itself, and its two sides would each
    // share an edge with two faces
    BOOST_CHECK_EQUAL(refusal(v3d::brep::mergeVertices(mesh, {0, at(mesh, glm::vec3(1.0F, 1.0F, 0.0F))})),
        "it would leave an edge shared by more than two faces");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::mergeVertices(mesh, {0})), "a merge needs at least two vertices, and 1 was given");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::mergeVertices(mesh, {0, 0})), "a merge needs at least two vertices, and 1 was given");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::mergeVertices(mesh, {0, 40})), "the mesh holds no vertex 40");
    BOOST_CHECK(same(mesh.snapshot(), before));
}

BOOST_AUTO_TEST_CASE(brep_extrude_refused_test) {
    v3d::brep::BRep mesh;
    cube(&mesh);
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    BOOST_CHECK_EQUAL(refusal(v3d::brep::extrudeFaces(mesh, {0, 40})), "the mesh holds no face 40");
    BOOST_CHECK_EQUAL(refusal(v3d::brep::insetFaces(mesh, {0, 9}, 0.25F)), "the mesh holds no face 9");
    BOOST_CHECK(same(mesh.snapshot(), before));
}

/**
 * A cube with an attribute on each domain, whose values on its edges and points are their own
 * numbers, so a test can tell which value a part kept.
 **/
void tagged(v3d::brep::BRep* mesh) {
    cube(mesh);
    v3d::brep::Attributes& attributes = mesh->attributes();
    const v3d::brep::Attributes::Counts counts = mesh->counts();
    BOOST_REQUIRE(attributes.add("id", v3d::brep::Domain::Point, v3d::brep::Type::Int, counts[0]).has_value());
    BOOST_REQUIRE(attributes.add("crease", v3d::brep::Domain::Edge, v3d::brep::Type::Float, counts[1]).has_value());
    BOOST_REQUIRE(attributes.add("flat", v3d::brep::Domain::Face, v3d::brep::Type::Bool, counts[2]).has_value());
    BOOST_REQUIRE(attributes.add("uv", v3d::brep::Domain::Corner, v3d::brep::Type::Uv, counts[3]).has_value());
    for (v3d::brep::Index point = 0; point < mesh->vertexCount(); point++) {
        (*attributes.values<std::int32_t>("id"))[point] = static_cast<std::int32_t>(point);
    }
    for (v3d::brep::Index edge = 0; edge < mesh->fullEdgeCount(); edge++) {
        (*attributes.values<float>("crease"))[edge] = static_cast<float>(edge);
    }
}

BOOST_AUTO_TEST_CASE(brep_operations_keep_edge_numbers_and_attributes_test) {
    // a closed mesh has as many edges as its points and faces less two, and every operation
    // leaves each pair naming one numbered edge and each attribute a value for each part
    const auto check = [](const v3d::brep::BRep& mesh) {
        sound(mesh);
        BOOST_CHECK_EQUAL(mesh.fullEdgeCount() + 2, mesh.vertexCount() + mesh.faceCount());
    };

    v3d::brep::BRep split;
    tagged(&split);
    BOOST_REQUIRE(v3d::brep::splitEdge(split, 0));
    check(split);
    BOOST_CHECK_EQUAL(split.fullEdgeCount(), 13U);
    // the edges that were there keep their numbers and their values
    for (v3d::brep::Index edge = 0; edge < 12; edge++) {
        BOOST_CHECK_EQUAL(split.attributes().values<float>("crease")->at(edge), static_cast<float>(edge));
    }

    v3d::brep::BRep cut;
    tagged(&cut);
    BOOST_REQUIRE(v3d::brep::splitFace(cut, 0, 0, at(cut, glm::vec3(1.0F, 1.0F, 0.0F))));
    check(cut);

    v3d::brep::BRep extruded;
    tagged(&extruded);
    BOOST_REQUIRE(v3d::brep::extrudeFaces(extruded, { 1 }));
    check(extruded);
    BOOST_CHECK_EQUAL(extruded.fullEdgeCount(), 20U);

    v3d::brep::BRep region;
    tagged(&region);
    BOOST_REQUIRE(v3d::brep::extrudeFaces(region, { 1, 2 }));
    check(region);

    v3d::brep::BRep inset;
    tagged(&inset);
    BOOST_REQUIRE(v3d::brep::insetFaces(inset, { 0, 1 }, 0.25F));
    check(inset);
    BOOST_CHECK_EQUAL(inset.fullEdgeCount(), 28U);
}

BOOST_AUTO_TEST_CASE(brep_merge_compacts_attributes_test) {
    // merging the two ends of an edge removes the edge and a point, and the values of the parts
    // left are the ones they had
    v3d::brep::BRep mesh;
    tagged(&mesh);
    const v3d::brep::Index far = at(mesh, glm::vec3(1.0F, 0.0F, 0.0F));
    const glm::vec3 kept = mesh.vertex(7)->point();
    BOOST_REQUIRE(v3d::brep::mergeVertices(mesh, { 0, far }));
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.vertexCount(), 7U);
    BOOST_CHECK_EQUAL(mesh.fullEdgeCount(), 11U);
    const std::vector<std::int32_t>& ids = *mesh.attributes().values<std::int32_t>("id");
    BOOST_REQUIRE_EQUAL(ids.size(), 7U);
    BOOST_CHECK_EQUAL(ids[0], 0);
    BOOST_CHECK((mesh.vertex(6)->point() == kept));
    BOOST_CHECK_EQUAL(ids[6], 7);

    // each edge left keeps the value it had, so none repeats
    std::vector<float> creases = *mesh.attributes().values<float>("crease");
    std::sort(creases.begin(), creases.end());
    BOOST_CHECK(std::adjacent_find(creases.begin(), creases.end()) == creases.end());
}

BOOST_AUTO_TEST_CASE(brep_merge_weld_numbers_the_joined_edge_once_test) {
    // two quads a gap apart, merged across it, share one numbered edge between them
    v3d::brep::BRep mesh;
    faces(&mesh, { { glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) },
        { glm::vec3(1.5F, 0.0F, 0.0F), glm::vec3(1.5F, 1.0F, 0.0F), glm::vec3(2.0F, 1.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F) } });
    BOOST_CHECK_EQUAL(mesh.fullEdgeCount(), 8U);
    BOOST_REQUIRE(v3d::brep::mergeVertices(mesh, {at(mesh, glm::vec3(1.0F, 0.0F, 0.0F)), at(mesh, glm::vec3(1.5F, 0.0F, 0.0F))}));
    BOOST_REQUIRE(v3d::brep::mergeVertices(mesh, {at(mesh, glm::vec3(1.0F, 1.0F, 0.0F)), at(mesh, glm::vec3(1.5F, 1.0F, 0.0F))}));
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.fullEdgeCount(), 7U);
}

/**
 * The UV a painted mesh's corner holds: a sum of its point's coordinates and its face's tag, so a
 * value blended between corners of one face is the UV of the blended point.
 **/
glm::vec2 paintedUv(const glm::vec3& point, std::int32_t tag) {
    return glm::vec2(point.x + (2.0F * point.y) + (10.0F * static_cast<float>(tag)), point.z - point.y);
}

/**
 * The colour a painted mesh's point holds: its coordinates.
 **/
glm::vec4 paintedColor(const glm::vec3& point) {
    return glm::vec4(point, 1.0F);
}

/**
 * A cube whose corners' UVs and points' colours follow from where they are, by paintedUv() and
 * paintedColor(), and whose faces are tagged with their numbers and edges with their numbers
 * plus one.
 **/
void painted(v3d::brep::BRep* mesh) {
    cube(mesh);
    v3d::brep::Attributes& attributes = mesh->attributes();
    const v3d::brep::Attributes::Counts counts = mesh->counts();
    BOOST_REQUIRE(attributes.add("tag", v3d::brep::Domain::Face, v3d::brep::Type::Int, counts[2]).has_value());
    BOOST_REQUIRE(attributes.add("crease", v3d::brep::Domain::Edge, v3d::brep::Type::Float, counts[1]).has_value());
    BOOST_REQUIRE(attributes.add("uv", v3d::brep::Domain::Corner, v3d::brep::Type::Uv, counts[3]).has_value());
    BOOST_REQUIRE(attributes.add("color", v3d::brep::Domain::Point, v3d::brep::Type::Color, counts[0]).has_value());
    for (v3d::brep::Index face = 0; face < mesh->faceCount(); face++) {
        (*attributes.values<std::int32_t>("tag"))[face] = static_cast<std::int32_t>(face);
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(*mesh, face)) {
            (*attributes.values<glm::vec2>("uv"))[edge] = paintedUv(mesh->vertex(mesh->edge(edge)->vertex())->point(), static_cast<std::int32_t>(face));
        }
    }
    for (v3d::brep::Index edge = 0; edge < mesh->fullEdgeCount(); edge++) {
        (*attributes.values<float>("crease"))[edge] = static_cast<float>(edge + 1);
    }
    for (v3d::brep::Index point = 0; point < mesh->vertexCount(); point++) {
        (*attributes.values<glm::vec4>("color"))[point] = paintedColor(mesh->vertex(point)->point());
    }
}

/**
 * Whether every corner's UV and every point's colour still follow from where it is, and its
 * face's tag, as painted() made them.
 **/
void stillPainted(const v3d::brep::BRep& mesh) {
    const std::vector<std::int32_t>& tags = *mesh.attributes().values<std::int32_t>("tag");
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>("uv");
    const std::vector<glm::vec4>& colors = *mesh.attributes().values<glm::vec4>("color");
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, face)) {
            const glm::vec3 point = mesh.vertex(mesh.edge(edge)->vertex())->point();
            BOOST_CHECK_MESSAGE(glm::distance(uvs[edge], paintedUv(point, tags[face])) < 0.0001F,
                "corner " + std::to_string(edge) + " of face " + std::to_string(face));
        }
    }
    for (v3d::brep::Index point = 0; point < mesh.vertexCount(); point++) {
        BOOST_CHECK_MESSAGE(glm::distance(colors[point], paintedColor(mesh.vertex(point)->point())) < 0.0001F, "point " + std::to_string(point));
    }
}

/**
 * The crease a painted mesh's half edge's numbered edge holds.
 **/
float creaseOf(const v3d::brep::BRep& mesh, v3d::brep::Index edge) {
    return mesh.attributes().values<float>("crease")->at(mesh.edge(edge)->fullEdge());
}

BOOST_AUTO_TEST_CASE(brep_split_edge_blends_attributes_test) {
    // the new point and the new corners either side of it take the values halfway along, and
    // both parts of the edge keep its crease
    v3d::brep::BRep mesh;
    painted(&mesh);
    const float crease = creaseOf(mesh, 0);
    const v3d::brep::Index pair = mesh.edge(0)->pair();
    const std::expected<v3d::brep::Index, v3d::type::Failure> middle = v3d::brep::splitEdge(mesh, 0);
    BOOST_REQUIRE(middle);
    sound(mesh);
    stillPainted(mesh);
    BOOST_CHECK_EQUAL(creaseOf(mesh, 0), crease);
    BOOST_CHECK_EQUAL(creaseOf(mesh, mesh.edge(0)->next()), crease);
    BOOST_CHECK_EQUAL(creaseOf(mesh, pair), crease);
}

BOOST_AUTO_TEST_CASE(brep_split_boundary_edge_blends_attributes_test) {
    // an edge with one face splits its corners in that face alone
    v3d::brep::BRep mesh;
    faces(&mesh, { { glm::vec3(0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) } });
    BOOST_REQUIRE(mesh.attributes().add("uv", v3d::brep::Domain::Corner, v3d::brep::Type::Uv, mesh.counts()[3]).has_value());
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 0)) {
        (*mesh.attributes().values<glm::vec2>("uv"))[edge] = paintedUv(mesh.vertex(mesh.edge(edge)->vertex())->point(), 0);
    }
    BOOST_REQUIRE(v3d::brep::splitEdge(mesh, 0));
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, 0)) {
        BOOST_CHECK_SMALL(glm::distance(mesh.attributes().values<glm::vec2>("uv")->at(edge), paintedUv(mesh.vertex(mesh.edge(edge)->vertex())->point(), 0)),
            0.0001F);
    }
}

BOOST_AUTO_TEST_CASE(brep_split_face_blends_attributes_test) {
    // the new face takes the face's tag, each corner of the new edge the face's corner at its
    // vertex, and the new edge no crease
    v3d::brep::BRep mesh;
    painted(&mesh);
    const std::expected<v3d::brep::Index, v3d::type::Failure> added = v3d::brep::splitFace(mesh, 1, at(mesh, glm::vec3(0.0F, 1.0F, 1.0F)),
        at(mesh, glm::vec3(1.0F, 0.0F, 1.0F)));
    BOOST_REQUIRE(added);
    sound(mesh);
    BOOST_CHECK_EQUAL(mesh.attributes().values<std::int32_t>("tag")->at(added.value_or(0)), 1);
    stillPainted(mesh);
    BOOST_CHECK_EQUAL(creaseOf(mesh, mesh.face(added.value_or(0))->edge()), 0.0F);
}

BOOST_AUTO_TEST_CASE(brep_extrude_blends_attributes_test) {
    // each quad of the ring takes the tag and the corners of the face it grows from. The edge
    // along the faces takes the outline's crease, and the edges up the extrusion none
    for (const std::vector<v3d::brep::Index>& chosen : { std::vector<v3d::brep::Index>{ 1 }, std::vector<v3d::brep::Index>{ 1, 2 } }) {
        v3d::brep::BRep mesh;
        painted(&mesh);
        const std::expected<std::vector<v3d::brep::Index>, v3d::type::Failure> ring = v3d::brep::extrudeFaces(mesh, chosen);
        BOOST_REQUIRE(ring);
        sound(mesh);
        stillPainted(mesh);
        for (const v3d::brep::Index quad : ring.value_or(std::vector<v3d::brep::Index>{})) {
            // a quad's sides run along the faces, down, along the outline and up
            const std::vector<v3d::brep::Index> sides = v3d::brep::faceLoop(mesh, quad);
            BOOST_REQUIRE_EQUAL(sides.size(), 4U);
            BOOST_CHECK_GT(creaseOf(mesh, sides[2]), 0.0F);
            BOOST_CHECK_EQUAL(creaseOf(mesh, sides[0]), creaseOf(mesh, sides[2]));
            BOOST_CHECK_EQUAL(creaseOf(mesh, sides[1]), 0.0F);
            BOOST_CHECK_EQUAL(creaseOf(mesh, sides[3]), 0.0F);
        }
    }
}

BOOST_AUTO_TEST_CASE(brep_inset_blends_attributes_test) {
    // the copy's points and corners move their values toward the face's averages as far as the
    // points move toward its centre, and the ring follows them
    v3d::brep::BRep mesh;
    painted(&mesh);
    BOOST_REQUIRE(v3d::brep::insetFaces(mesh, { 0, 1 }, 0.25F));
    sound(mesh);
    stillPainted(mesh);
}

BOOST_AUTO_TEST_CASE(brep_merge_averages_point_attributes_test) {
    // the merged point's colour is the average of the merged points', and the corners of the
    // faces that keep them keep their values
    v3d::brep::BRep mesh;
    painted(&mesh);
    const v3d::brep::Index far = at(mesh, glm::vec3(1.0F, 1.0F, 1.0F));
    const std::expected<v3d::brep::Index, v3d::type::Failure> merged = v3d::brep::mergeVertices(mesh, { at(mesh, glm::vec3(1.0F, 1.0F, 0.0F)), far });
    BOOST_REQUIRE(merged);
    sound(mesh);
    BOOST_CHECK_SMALL(glm::distance(mesh.attributes().values<glm::vec4>("color")->at(merged.value_or(0)), glm::vec4(1.0F, 1.0F, 0.5F, 1.0F)), 0.0001F);
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>("uv");
    const std::vector<std::int32_t>& tags = *mesh.attributes().values<std::int32_t>("tag");
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, face)) {
            if (mesh.edge(edge)->vertex() != merged.value_or(0)) {
                BOOST_CHECK_SMALL(glm::distance(uvs[edge], paintedUv(mesh.vertex(mesh.edge(edge)->vertex())->point(), tags[face])), 0.0001F);
            }
        }
    }
}

};  // namespace
