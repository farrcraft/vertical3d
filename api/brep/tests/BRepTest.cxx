/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Built.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Operations.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>
#include <api/type/geometry/AABBox.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * The reason a check gave, or nothing when it passed.
 **/
std::string reason(const std::expected<void, v3d::type::Failure>& checked) {
    return checked ? std::string() : checked.error().reason;
}

/**
 * A mesh built from faces, each its points in loop order. A point two faces share is one vertex.
 **/
boost::shared_ptr<v3d::brep::BRep> built(const std::vector<std::vector<glm::vec3>>& faces) {
    const std::expected<v3d::brep::build::Built, v3d::type::Failure> made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(faces), v3d::brep::build::Options{});
    BOOST_REQUIRE(made.has_value());
    return made->mesh;
}

/**
 * A unit square in the plane at z, wound counter-clockwise seen from above, so it faces down.
 **/
std::vector<glm::vec3> quad(float z) {
    std::vector<glm::vec3> vertices;
    vertices.push_back(glm::vec3(0.0F, 0.0F, z));
    vertices.push_back(glm::vec3(1.0F, 0.0F, z));
    vertices.push_back(glm::vec3(1.0F, 1.0F, z));
    vertices.push_back(glm::vec3(0.0F, 1.0F, z));
    return vertices;
}

BOOST_AUTO_TEST_CASE(brep_empty_test) {
    v3d::brep::BRep mesh;

    BOOST_CHECK_EQUAL(mesh.vertexCount(), 0U);
    BOOST_CHECK_EQUAL(mesh.edgeCount(), 0U);
    BOOST_CHECK_EQUAL(mesh.faceCount(), 0U);

    // out of range lookups are null rather than an overrun
    BOOST_CHECK(mesh.vertex(0) == nullptr);
    BOOST_CHECK(mesh.edge(0) == nullptr);
    BOOST_CHECK(mesh.face(0) == nullptr);

    // and an empty mesh bounds an empty box at the origin
    const v3d::type::geometry::AABBox bound = mesh.bound();
    BOOST_CHECK_EQUAL((bound.min() == glm::vec3(0.0F)), true);
    BOOST_CHECK_EQUAL((bound.max() == glm::vec3(0.0F)), true);
}

BOOST_AUTO_TEST_CASE(brep_face_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = built({ quad(0.0F) });
    // the loop runs clockwise seen from below, so the normal found from its points points down
    const glm::vec3 normal(0.0F, 0.0F, -1.0F);

    BOOST_CHECK_EQUAL(mesh->vertexCount(), 4U);
    BOOST_CHECK_EQUAL(mesh->edgeCount(), 4U);
    BOOST_CHECK_EQUAL(mesh->faceCount(), 1U);

    // the face points at the first of its edges
    const v3d::brep::Face* face = mesh->face(0);
    BOOST_REQUIRE(face != nullptr);
    BOOST_CHECK_EQUAL(face->edge(), 0U);
    BOOST_CHECK_EQUAL((face->normal() == normal), true);

    // whose half edges form a closed ring, all of them belonging to that face
    for (unsigned int index = 0; index < 4; ++index) {
        const v3d::brep::HalfEdge* edge = mesh->edge(index);
        BOOST_REQUIRE(edge != nullptr);
        BOOST_CHECK_EQUAL(edge->face(), 0U);
        BOOST_CHECK_EQUAL(edge->next(), (index + 1) % 4);
        BOOST_CHECK_EQUAL(edge->vertex(), index);
    }

    // a lone face has nothing to pair its edges with, so they keep the sentinel
    BOOST_CHECK_EQUAL(mesh->edge(0)->pair(), v3d::brep::INVALID_ID);
    BOOST_CHECK_EQUAL(v3d::brep::BRep::INVALID_ID, v3d::brep::INVALID_ID);

    // the bound spans the quad
    const v3d::type::geometry::AABBox bound = mesh->bound();
    BOOST_CHECK_EQUAL((bound.min() == glm::vec3(0.0F, 0.0F, 0.0F)), true);
    BOOST_CHECK_EQUAL((bound.max() == glm::vec3(1.0F, 1.0F, 0.0F)), true);
}

BOOST_AUTO_TEST_CASE(brep_face_loop_test) {
    const boost::shared_ptr<v3d::brep::BRep> mesh = built({ quad(0.0F) });

    // the loop walks the ring once and then stops
    const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(*mesh, 0);
    BOOST_REQUIRE_EQUAL(loop.size(), 4U);

    // and each entry resolves to the vertex its half edge ends at
    glm::vec3 sum(0.0F);
    for (const v3d::brep::Index entry : loop) {
        sum += mesh->vertex(mesh->edge(entry)->vertex())->point();
    }

    // and center averages those vertices
    glm::vec3 middle = v3d::brep::center(*mesh, 0);
    BOOST_CHECK_CLOSE(middle[0], 0.5F, 0.01F);
    BOOST_CHECK_CLOSE(middle[1], 0.5F, 0.01F);
    BOOST_CHECK_EQUAL(middle[2], 0.0F);
    BOOST_CHECK_EQUAL((middle == (sum / 4.0F)), true);
}

BOOST_AUTO_TEST_CASE(brep_shared_vertex_test) {
    // a second square beside the first shares the two vertices of their edge, and has half
    // edges of its own, the shared one paired with the first square's. A square somewhere else
    // adds all of its own
    std::vector<glm::vec3> beside = quad(0.0F);
    for (glm::vec3& point : beside) {
        point.x += 1.0F;
    }
    const boost::shared_ptr<v3d::brep::BRep> mesh = built({ quad(0.0F), beside, quad(2.0F) });
    BOOST_CHECK_EQUAL(mesh->vertexCount(), 10U);
    BOOST_CHECK_EQUAL(mesh->edgeCount(), 12U);
    BOOST_CHECK_EQUAL(mesh->faceCount(), 3U);
    BOOST_CHECK_EQUAL(mesh->face(1)->edge(), 4U);
    BOOST_CHECK_EQUAL(mesh->edge(2)->pair(), 4U);
    BOOST_CHECK_EQUAL(mesh->edge(4)->pair(), 2U);

    const v3d::type::geometry::AABBox bound = mesh->bound();
    BOOST_CHECK_EQUAL((bound.min() == glm::vec3(0.0F, 0.0F, 0.0F)), true);
    BOOST_CHECK_EQUAL((bound.max() == glm::vec3(2.0F, 1.0F, 2.0F)), true);
}

BOOST_AUTO_TEST_CASE(brep_copy_test) {
    const v3d::brep::BRep original = *built({ quad(0.0F) });

    // a mesh is geometry alone, so a copy is a separate mesh with the same parts
    v3d::brep::BRep copy = original;
    BOOST_CHECK_EQUAL(copy.vertexCount(), original.vertexCount());
    copy.vertex(0)->point(glm::vec3(9.0F, 0.0F, 0.0F));
    BOOST_CHECK(original.vertex(0)->point() != glm::vec3(9.0F, 0.0F, 0.0F));
}

/**
 * A mesh built face by face refers only to what it holds. A mesh with a reference past what it
 * holds, as a hand-edited document might have, fails validation and names that reference.
 **/
BOOST_AUTO_TEST_CASE(brep_validate_test) {
    v3d::brep::BRep mesh = *built({ quad(0.0F) });
    BOOST_CHECK_EQUAL(reason(mesh.validate()), "");

    mesh.edge(2)->next(40);
    BOOST_CHECK_EQUAL(reason(mesh.validate()), "edge 2 names something the mesh does not hold");

    mesh.edge(2)->next(3);
    mesh.face(0)->edge(v3d::brep::INVALID_ID);
    BOOST_CHECK_EQUAL(reason(mesh.validate()), "face 0 names an edge the mesh does not hold");
}

/**
 * A ring that does not close ends a face's loop after each edge has been walked once.
 **/
BOOST_AUTO_TEST_CASE(brep_open_ring_test) {
    v3d::brep::BRep mesh = *built({ quad(0.0F) });
    // the last edge points back into the ring part way round, so it never reaches the first
    mesh.edge(3)->next(1);
    const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, 0);
    const std::vector<v3d::brep::Index> walked = {0, 1, 2, 3};
    BOOST_CHECK_EQUAL_COLLECTIONS(loop.begin(), loop.end(), walked.begin(), walked.end());
    BOOST_CHECK_LE(loop.size(), mesh.edgeCount());
}

/**
 * A face's u runs along its first edge and v is square to it, both in its plane. On the top
 * of a unit cube they are x and y. On its +x side they are y and z.
 **/
BOOST_AUTO_TEST_CASE(brep_face_uv_of_a_cube_face_test) {
    const std::vector<glm::vec3> side{ glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 1.0F),
        glm::vec3(1.0F, 0.0F, 1.0F) };
    const v3d::brep::BRep mesh = *built({ quad(1.0F), side });

    glm::vec3 u(0.0F);
    glm::vec3 v(0.0F);
    v3d::brep::faceUV(mesh, 0, &u, &v);
    BOOST_CHECK_SMALL(glm::length(u - glm::vec3(1.0F, 0.0F, 0.0F)), 1e-6F);
    BOOST_CHECK_SMALL(glm::length(v - glm::vec3(0.0F, 1.0F, 0.0F)), 1e-6F);

    v3d::brep::faceUV(mesh, 1, &u, &v);
    BOOST_CHECK_SMALL(glm::length(u - glm::vec3(0.0F, 1.0F, 0.0F)), 1e-6F);
    BOOST_CHECK_SMALL(glm::length(v - glm::vec3(0.0F, 0.0F, 1.0F)), 1e-6F);
}

/**
 * A face whose first two edges run along one line takes the next edge that turns, rather than
 * normalising a zero cross product. A face whose vertices all lie on a line leaves u and v as
 * they were.
 **/
BOOST_AUTO_TEST_CASE(brep_face_uv_of_a_degenerate_face_test) {
    const std::vector<glm::vec3> straight{ glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F),
        glm::vec3(2.0F, 1.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F) };
    const std::vector<glm::vec3> line{ glm::vec3(0.0F, 0.0F, 5.0F), glm::vec3(1.0F, 0.0F, 5.0F), glm::vec3(2.0F, 0.0F, 5.0F) };
    const v3d::brep::BRep mesh = *built({ straight, line });

    glm::vec3 u(0.0F);
    glm::vec3 v(0.0F);
    v3d::brep::faceUV(mesh, 0, &u, &v);
    BOOST_CHECK_SMALL(glm::length(u - glm::vec3(1.0F, 0.0F, 0.0F)), 1e-6F);
    BOOST_CHECK_SMALL(glm::length(v - glm::vec3(0.0F, 1.0F, 0.0F)), 1e-6F);

    u = glm::vec3(7.0F);
    v = glm::vec3(9.0F);
    v3d::brep::faceUV(mesh, 1, &u, &v);
    BOOST_CHECK_EQUAL((u == glm::vec3(7.0F)), true);
    BOOST_CHECK_EQUAL((v == glm::vec3(9.0F)), true);
}

/**
 * A unit cube from the origin to (1, 1, 1), each face wound clockwise seen from outside, so
 * every half edge finds its pair. Faces 0 to 5 are bottom, top, front (y = 0), back, left
 * (x = 0) and right. Vertex 0 is the corner at the origin.
 **/
v3d::brep::BRep cube() {
    const glm::vec3 origin(0.0F, 0.0F, 0.0F);
    const glm::vec3 x(1.0F, 0.0F, 0.0F);
    const glm::vec3 y(0.0F, 1.0F, 0.0F);
    const glm::vec3 z(0.0F, 0.0F, 1.0F);
    return *built({ { origin, x, x + y, y }, { z, y + z, x + y + z, x + z }, { origin, z, x + z, x }, { y, x + y, x + y + z, y + z },
        { origin, y, y + z, z }, { x, x + z, x + y + z, x + y } });
}

BOOST_AUTO_TEST_CASE(brep_strict_cube_test) {
    const v3d::brep::BRep mesh = cube();
    BOOST_REQUIRE_EQUAL(mesh.edgeCount(), 24U);
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "");
    for (v3d::brep::Index id = 0; id < mesh.edgeCount(); id++) {
        BOOST_CHECK(mesh.edge(id)->pair() != v3d::brep::INVALID_ID);
    }

    // an open mesh has a boundary, and an edge with no pair is not a fault
    const v3d::brep::BRep open = *built({ quad(0.0F) });
    BOOST_CHECK(open.validateStrict().has_value());
}

BOOST_AUTO_TEST_CASE(brep_strict_pair_test) {
    v3d::brep::BRep mesh = cube();
    const v3d::brep::Index pair = mesh.edge(0)->pair();
    mesh.edge(pair)->pair(v3d::brep::INVALID_ID);
    BOOST_CHECK(mesh.validate().has_value());
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "edge 0's pair " + std::to_string(pair) + " does not pair it back");

    // an edge paired with itself is no pair
    mesh.edge(pair)->pair(0);
    mesh.edge(5)->pair(5);
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "edge 5's pair 5 does not pair it back");
}

BOOST_AUTO_TEST_CASE(brep_strict_loop_test) {
    v3d::brep::BRep mesh = cube();
    // the last edge of the first face points back into the ring part way round
    mesh.edge(3)->next(1);
    BOOST_CHECK(mesh.validate().has_value());
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "face 0's loop does not close");

    // and a chain that runs off into nothing does not close either
    mesh.edge(3)->next(v3d::brep::INVALID_ID);
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "face 0's loop does not close");
}

BOOST_AUTO_TEST_CASE(brep_strict_face_test) {
    v3d::brep::BRep mesh = cube();
    mesh.edge(1)->face(2);
    BOOST_CHECK(mesh.validate().has_value());
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "edge 1 is in face 0's loop and names face 2");

    mesh.edge(1)->face(v3d::brep::INVALID_ID);
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "edge 1 is in face 0's loop and names face none");
}

BOOST_AUTO_TEST_CASE(brep_strict_span_test) {
    // a face that goes out to a vertex and comes straight back runs twice between the same
    // two vertices. Its half edges pair with each other, so only this check finds it. build::mesh()
    // refuses such a face, so its parts are laid by hand
    v3d::brep::BRep mesh;
    mesh.addVertex(v3d::brep::Vertex(glm::vec3(0.0F, 0.0F, 0.0F)));
    mesh.addVertex(v3d::brep::Vertex(glm::vec3(1.0F, 0.0F, 0.0F)));
    mesh.addVertex(v3d::brep::Vertex(glm::vec3(1.0F, 1.0F, 0.0F)));
    const std::vector<v3d::brep::Index> corners{ 0, 1, 2, 1 };
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        v3d::brep::HalfEdge half(corners[corner]);
        half.face(0);
        half.next(static_cast<v3d::brep::Index>((corner + 1) % corners.size()));
        mesh.addEdge(half);
    }
    mesh.edge(0)->pair(1);
    mesh.edge(1)->pair(0);
    mesh.edge(2)->pair(3);
    mesh.edge(3)->pair(2);
    mesh.numberEdges();
    mesh.addFace(v3d::brep::Face(glm::vec3(0.0F, 0.0F, 1.0F), 0));
    BOOST_CHECK(mesh.validate().has_value());
    BOOST_CHECK_EQUAL(reason(mesh.validateStrict()), "face 0 has two edges between vertices 0 and 1");
}

BOOST_AUTO_TEST_CASE(brep_walk_corner_test) {
    const v3d::brep::BRep mesh = cube();
    BOOST_REQUIRE(mesh.vertex(0)->point() == glm::vec3(0.0F, 0.0F, 0.0F));

    // bottom, front and left meet at the origin
    const std::vector<v3d::brep::Index> faces = v3d::brep::facesAround(mesh, 0);
    const std::vector<v3d::brep::Index> expected = {0, 2, 4};
    BOOST_CHECK_EQUAL_COLLECTIONS(faces.begin(), faces.end(), expected.begin(), expected.end());

    // three half edges leave the corner, one along each axis, each in one of those faces
    const std::vector<v3d::brep::Index> leaving = v3d::brep::edgesFrom(mesh, 0);
    BOOST_REQUIRE_EQUAL(leaving.size(), 3U);
    glm::vec3 sum(0.0F);
    for (const v3d::brep::Index id : leaving) {
        const glm::vec3 end = mesh.vertex(mesh.edge(id)->vertex())->point();
        BOOST_CHECK_CLOSE(glm::length(end), 1.0F, 0.001F);
        sum += end;
        BOOST_CHECK(std::find(faces.begin(), faces.end(), mesh.edge(id)->face()) != faces.end());
    }
    BOOST_CHECK(sum == glm::vec3(1.0F, 1.0F, 1.0F));

    // a vertex the mesh does not hold has nothing round it
    BOOST_CHECK(v3d::brep::facesAround(mesh, 99).empty());
    BOOST_CHECK(v3d::brep::edgesFrom(mesh, 99).empty());
}

BOOST_AUTO_TEST_CASE(brep_newell_normal_test) {
    const v3d::brep::BRep mesh = cube();
    // every face of the cube points out of it
    const glm::vec3 outward[6] = {
        glm::vec3(0.0F, 0.0F, -1.0F), glm::vec3(0.0F, 0.0F, 1.0F), glm::vec3(0.0F, -1.0F, 0.0F),
        glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(-1.0F, 0.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F) };
    for (v3d::brep::Index face = 0; face < 6; face++) {
        BOOST_CHECK_SMALL(glm::length(v3d::brep::newellNormal(mesh, face) - outward[face]), 1e-6F);
    }

    // a quad with one corner lifted out of its plane still gets a unit normal close to the
    // plane's, tipped away from the lifted corner. It is wound clockwise seen from above
    const v3d::brep::BRep bent = *built({ { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(1.0F, 1.0F, 0.2F),
        glm::vec3(1.0F, 0.0F, 0.0F) } });
    const glm::vec3 normal = v3d::brep::newellNormal(bent, 0);
    BOOST_CHECK_CLOSE(glm::length(normal), 1.0F, 0.001F);
    BOOST_CHECK_GT(normal.z, 0.98F);
    BOOST_CHECK_LT(normal.x, 0.0F);
    BOOST_CHECK_LT(normal.y, 0.0F);

    // a face on a line has no area and no normal
    const v3d::brep::BRep line = *built({ { glm::vec3(0.0F, 0.0F, 0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(2.0F, 0.0F, 0.0F) } });
    BOOST_CHECK(v3d::brep::newellNormal(line, 0) == glm::vec3(0.0F));
    BOOST_CHECK(v3d::brep::newellNormal(line, 7) == glm::vec3(0.0F));
}

BOOST_AUTO_TEST_CASE(brep_changes_test) {
    v3d::brep::BRep mesh;
    BOOST_CHECK_EQUAL(mesh.changes(), 0U);

    // adding a part counts, and so does a restore
    mesh.addVertex(v3d::brep::Vertex(glm::vec3(0.0F)));
    BOOST_CHECK_EQUAL(mesh.changes(), 1U);
    mesh.restore(built({ quad(0.0F) })->snapshot());
    const std::uint64_t whole = mesh.changes();
    BOOST_CHECK_EQUAL(whole, 2U);

    // a part changed in place is counted by touch(), and a restore counts
    const v3d::brep::BRep::Snapshot before = mesh.snapshot();
    mesh.vertex(0)->point(glm::vec3(5.0F));
    mesh.touch();
    BOOST_CHECK_EQUAL(mesh.changes(), whole + 1);
    mesh.restore(before);
    BOOST_CHECK_EQUAL(mesh.changes(), whole + 2);

    // an operation counts, because it works through the mesh
    BOOST_REQUIRE(v3d::brep::splitEdge(mesh, 0).has_value());
    BOOST_CHECK_GT(mesh.changes(), whole + 2);
}

};  // namespace
