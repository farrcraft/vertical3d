/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Triangulation.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/scene/deform/wrap/Nearest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::deform::wrap::Binding;
using v3d::editor::scene::deform::wrap::Nearest;

/** Where a place is. **/
glm::vec3 at(std::span<const glm::vec3> positions, const Binding::Place& place) {
    glm::vec3 sum(0.0F);
    for (std::size_t corner = 0; corner < 3; corner++) {
        sum += positions[place.corners[corner]] * place.shares[corner];
    }
    return sum;
}

BOOST_AUTO_TEST_SUITE(deform_wrap_nearest_test)

/**
 * The nearest place on a triangle is straight below a point above it, and on a side or a corner for
 * one beside it.
 **/
BOOST_AUTO_TEST_CASE(the_place_is_inside_on_a_side_or_on_a_corner) {
    const std::vector<glm::vec3> positions = { { 0.0F, 0.0F, 0.0F }, { 4.0F, 0.0F, 0.0F }, { 0.0F, 4.0F, 0.0F } };
    const Nearest nearest(positions, { { 0, 1, 2 } });
    BOOST_CHECK((nearest.to({ 1.0F, 1.0F, 3.0F }).shares == std::array<float, 3>{ 0.5F, 0.25F, 0.25F }));
    BOOST_CHECK((nearest.to({ 1.0F, -2.0F, 1.0F }).shares == std::array<float, 3>{ 0.75F, 0.25F, 0.0F }));
    BOOST_CHECK((nearest.to({ 4.0F, 4.0F, 0.0F }).shares == std::array<float, 3>{ 0.0F, 0.5F, 0.5F }));
    BOOST_CHECK((nearest.to({ -1.0F, -1.0F, 0.0F }).shares == std::array<float, 3>{ 1.0F, 0.0F, 0.0F }));
}

/**
 * The tree of boxes finds a place as near as looking at every triangle does.
 **/
BOOST_AUTO_TEST_CASE(the_tree_finds_what_a_search_of_all_finds) {
    const boost::shared_ptr<v3d::brep::BRep> cylinder = v3d::brep::cylinder();
    const std::vector<glm::vec3> positions = v3d::editor::scene::deform::pointsOf(*cylinder);
    std::vector<Nearest::Triangle> triangles;
    for (v3d::brep::Index face = 0; face < cylinder->faceCount(); face++) {
        for (const Nearest::Triangle& triangle : v3d::brep::triangulateFace(*cylinder, face)) {
            triangles.push_back(triangle);
        }
    }
    BOOST_REQUIRE_GT(triangles.size(), 8U);
    const Nearest tree(positions, triangles);
    for (int each = 0; each < 125; each++) {
        const glm::vec3 point = (glm::vec3(each % 5, (each / 5) % 5, each / 25) - 2.0F) * glm::vec3(0.37F, 0.41F, 0.43F);
        float least = std::numeric_limits<float>::max();
        for (const Nearest::Triangle& triangle : triangles) {
            least = glm::min(least, glm::distance(point, at(positions, Nearest(positions, { triangle }).to(point))));
        }
        BOOST_CHECK_SMALL(glm::distance(point, at(positions, tree.to(point))) - least, 1e-5F);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
