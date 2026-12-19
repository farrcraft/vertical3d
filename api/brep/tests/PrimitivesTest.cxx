/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Face.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/type/geometry/AABBox.h>
#include <api/brep/Primitives.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * The reason a check gave, or nothing when it passed.
 **/
std::string reason(const std::expected<void, v3d::type::Failure>& checked) {
    return checked ? std::string() : checked.error().reason;
}

/**
 * Every primitive is a unit across and centred on the origin, so one placed by its
 * transform lands where the transform says rather than where its geometry was built.
 **/
void checkUnitCentred(const boost::shared_ptr<v3d::brep::BRep>& mesh, bool flat) {
    const v3d::type::geometry::AABBox bound = mesh->bound();
    const glm::vec3 min = bound.min();
    const glm::vec3 max = bound.max();

    BOOST_CHECK_SMALL(min.x + max.x, 0.0001F);
    BOOST_CHECK_SMALL(min.y + max.y, 0.0001F);
    BOOST_CHECK_SMALL(min.z + max.z, 0.0001F);

    BOOST_CHECK_CLOSE(max.x - min.x, 1.0F, 1.0F);
    BOOST_CHECK_CLOSE(max.z - min.z, 1.0F, 1.0F);
    if (flat) {
        BOOST_CHECK_SMALL(max.y - min.y, 0.0001F);
    } else {
        BOOST_CHECK_CLOSE(max.y - min.y, 1.0F, 1.0F);
    }
}

BOOST_AUTO_TEST_CASE(create_poly_cube_test) {
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();

    BOOST_CHECK_EQUAL(cube->faceCount(), 6U);
    BOOST_CHECK_EQUAL(cube->vertexCount(), 8U);
    BOOST_CHECK_EQUAL(cube->edgeCount(), 24U);
    checkUnitCentred(cube, false);
}

BOOST_AUTO_TEST_CASE(create_poly_plane_test) {
    const boost::shared_ptr<v3d::brep::BRep> plane = v3d::brep::plane();

    BOOST_CHECK_EQUAL(plane->faceCount(), 1U);
    BOOST_CHECK_EQUAL(plane->vertexCount(), 4U);
    // the plane lies in xz, because up is +y everywhere in the editor
    checkUnitCentred(plane, true);
}

BOOST_AUTO_TEST_CASE(create_poly_cylinder_test) {
    const boost::shared_ptr<v3d::brep::BRep> cylinder = v3d::brep::cylinder();

    // eight walls and no caps
    BOOST_CHECK_EQUAL(cylinder->faceCount(), 8U);
    // the ring closes without repeating its first point
    BOOST_CHECK_EQUAL(cylinder->vertexCount(), 16U);
    checkUnitCentred(cylinder, false);
}

BOOST_AUTO_TEST_CASE(create_poly_cone_test) {
    const boost::shared_ptr<v3d::brep::BRep> cone = v3d::brep::cone();

    BOOST_CHECK_EQUAL(cone->faceCount(), 8U);
    // eight around the base and the apex
    BOOST_CHECK_EQUAL(cone->vertexCount(), 9U);
    checkUnitCentred(cone, false);
}

BOOST_AUTO_TEST_CASE(create_poly_strict_test) {
    // every primitive is sound enough for a topology change to be checked against. The plane,
    // the cylinder and the cone are open, so their boundary edges have no pair
    const boost::shared_ptr<v3d::brep::BRep> primitives[4] = {
        v3d::brep::cube(), v3d::brep::plane(),
        v3d::brep::cylinder(), v3d::brep::cone() };
    for (const boost::shared_ptr<v3d::brep::BRep>& primitive : primitives) {
        BOOST_CHECK_EQUAL(reason(primitive->validateStrict()), "");
    }
}

BOOST_AUTO_TEST_CASE(create_poly_winding_test) {
    // every face is wound clockwise seen from outside, so the normal its points give is the
    // one it was made with, and points away from the middle of the primitive
    const boost::shared_ptr<v3d::brep::BRep> primitives[4] = {
        v3d::brep::cube(), v3d::brep::plane(),
        v3d::brep::cylinder(), v3d::brep::cone() };
    for (const boost::shared_ptr<v3d::brep::BRep>& primitive : primitives) {
        for (v3d::brep::Index face = 0; face < primitive->faceCount(); face++) {
            const glm::vec3 stored = primitive->face(face)->normal();
            BOOST_CHECK_SMALL(glm::distance(stored, v3d::brep::newellNormal(*primitive, face)), 0.001F);
            if (primitive->faceCount() > 1) {
                BOOST_CHECK_GT(glm::dot(stored, v3d::brep::center(*primitive, face)), 0.0F);
            }
        }
    }
}

/**
 * Each face's texture coordinates in loop order, as a polygon in the unit square.
 **/
std::vector<glm::vec2> uvLoop(const v3d::brep::BRep& mesh, v3d::brep::Index face) {
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    std::vector<glm::vec2> loop;
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, face)) {
        loop.push_back(uvs[edge]);
    }
    return loop;
}

/**
 * Twice a polygon's signed area, positive when it winds counter-clockwise.
 **/
float twiceArea(const std::vector<glm::vec2>& loop) {
    float sum = 0.0F;
    for (std::size_t corner = 0; corner < loop.size(); corner++) {
        const glm::vec2& at = loop[corner];
        const glm::vec2& after = loop[(corner + 1) % loop.size()];
        sum += (at.x * after.y) - (after.x * at.y);
    }
    return sum;
}

/**
 * Whether a point is strictly inside a convex polygon that winds clockwise.
 **/
bool inside(const glm::vec2& point, const std::vector<glm::vec2>& loop) {
    for (std::size_t corner = 0; corner < loop.size(); corner++) {
        const glm::vec2 along = loop[(corner + 1) % loop.size()] - loop[corner];
        const glm::vec2 toward = point - loop[corner];
        if ((along.x * toward.y) - (along.y * toward.x) >= 0.0F) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_CASE(create_poly_uvs_test) {
    // each primitive's faces lie in the unit square, wind the way their loops do seen from
    // outside, so a texture is not mirrored, and overlap nowhere
    const std::array<std::pair<boost::shared_ptr<v3d::brep::BRep>, float>, 4> primitives{ {
        // the area each one's faces cover in the square
        { v3d::brep::cube(), 6.0F / 16.0F }, { v3d::brep::plane(), 1.0F },
        { v3d::brep::cylinder(), 0.5F }, { v3d::brep::cone(), 8.0F * 0.5F * 0.25F * 0.25F * std::sin(glm::two_pi<float>() / 8.0F) } } };
    for (const auto& [primitive, covered] : primitives) {
        const v3d::brep::Layer* layer = primitive->attributes().find(v3d::brep::Attributes::UV);
        BOOST_REQUIRE(layer != nullptr);
        BOOST_CHECK((layer->domain == v3d::brep::Domain::Corner));
        BOOST_CHECK((layer->type == v3d::brep::Type::Uv));
        BOOST_CHECK(primitive->attributes().find(v3d::brep::Attributes::FLAT) == nullptr);

        std::vector<std::vector<glm::vec2>> loops;
        float total = 0.0F;
        for (v3d::brep::Index face = 0; face < primitive->faceCount(); face++) {
            loops.push_back(uvLoop(*primitive, face));
            for (const glm::vec2& uv : loops.back()) {
                BOOST_CHECK(uv.x >= 0.0F && uv.x <= 1.0F && uv.y >= 0.0F && uv.y <= 1.0F);
            }
            BOOST_CHECK_LT(twiceArea(loops.back()), 0.0F);
            total -= twiceArea(loops.back()) * 0.5F;
        }
        BOOST_CHECK_CLOSE(total, covered, 0.01F);

        // a grid of points finds no place two faces both cover
        const int steps = 64;
        for (int x = 0; x < steps; x++) {
            for (int y = 0; y < steps; y++) {
                const glm::vec2 point((static_cast<float>(x) + 0.5F) / steps, (static_cast<float>(y) + 0.5F) / steps);
                int covering = 0;
                for (const std::vector<glm::vec2>& loop : loops) {
                    covering += inside(point, loop) ? 1 : 0;
                }
                BOOST_CHECK_LE(covering, 1);
            }
        }
    }
}

/**
 * The half edge before one in its face's loop, which ends at the vertex it starts from.
 **/
v3d::brep::Index before(const v3d::brep::BRep& mesh, v3d::brep::Index edge) {
    const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, mesh.edge(edge)->face());
    return *std::find_if(loop.begin(), loop.end(), [&](v3d::brep::Index other) { return mesh.edge(other)->next() == edge; });
}

BOOST_AUTO_TEST_CASE(create_poly_cube_uvs_meet_along_shared_edges_test) {
    // the front is beside the top, the bottom and both sides in the cross, so each corner of
    // those four edges has one texture coordinate on either side of it. A half edge's corner is
    // where it ends, and its pair ends where it starts
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    const std::vector<glm::vec2>& uvs = *cube->attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    int shared = 0;
    for (const v3d::brep::Index edge : v3d::brep::faceLoop(*cube, 0)) {
        const v3d::brep::Index pair = cube->edge(edge)->pair();
        if (uvs[edge] == uvs[before(*cube, pair)] && uvs[before(*cube, edge)] == uvs[pair]) {
            shared++;
        }
    }
    BOOST_CHECK_EQUAL(shared, 4);
}

};  // namespace
