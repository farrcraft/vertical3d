/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/type/geometry/AABBox.h>
#include <api/brep/Primitives.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>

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

};  // namespace
