/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/gltf/internal/Tangents.h>

#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::gltf::internal::Corner;
using v3d::interchange::gltf::internal::tangentsOf;

constexpr glm::vec3 UP(0.0F, 0.0F, 1.0F);

/** A triangle in the xy plane, facing +z, with the UVs given. **/
std::vector<Corner> triangle(const glm::vec2& first, const glm::vec2& second, const glm::vec2& third) {
    return { { .point = { 0.0F, 0.0F, 0.0F }, .normal = UP, .uv = first }, { .point = { 1.0F, 0.0F, 0.0F }, .normal = UP, .uv = second },
        { .point = { 0.0F, 1.0F, 0.0F }, .normal = UP, .uv = third } };
}

BOOST_AUTO_TEST_SUITE(gltf_tangent_test)

BOOST_AUTO_TEST_CASE(a_tangent_runs_along_u_test) {
    for (const glm::vec4& tangent : tangentsOf(triangle({ 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F }))) {
        BOOST_CHECK(tangent == glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
    }
    // u runs up y, and v along x, so the UVs are seen from behind
    for (const glm::vec4& tangent : tangentsOf(triangle({ 0.0F, 0.0F }, { 0.0F, 1.0F }, { 1.0F, 0.0F }))) {
        BOOST_CHECK(tangent == glm::vec4(0.0F, 1.0F, 0.0F, -1.0F));
    }
}

BOOST_AUTO_TEST_CASE(uvs_of_no_area_have_a_tangent_square_to_the_normal_test) {
    for (const glm::vec4& tangent : tangentsOf(triangle({ 0.0F, 0.0F }, { 0.0F, 0.0F }, { 0.0F, 0.0F }))) {
        BOOST_CHECK_SMALL(glm::dot(glm::vec3(tangent), UP), 0.0001F);
        BOOST_CHECK_CLOSE(glm::length(glm::vec3(tangent)), 1.0F, 0.001F);
        BOOST_CHECK_EQUAL(tangent.w, 1.0F);
    }
}

/** Two triangles share the tangents of the corners they share, and mirrored ones do not. **/
BOOST_AUTO_TEST_CASE(corners_alike_share_a_tangent_test) {
    std::vector<Corner> corners = triangle({ 0.0F, 0.0F }, { 1.0F, 0.0F }, { 0.0F, 1.0F });
    // the second triangle's u leans, and it shares the first corner
    corners.push_back(corners[0]);
    corners.push_back({ .point = { 0.0F, 1.0F, 0.0F }, .normal = UP, .uv = { 0.0F, 1.0F } });
    corners.push_back({ .point = { -1.0F, 0.0F, 0.0F }, .normal = UP, .uv = { -1.0F, 1.0F } });
    std::vector<glm::vec4> tangents = tangentsOf(corners);
    BOOST_CHECK(tangents[0] == tangents[3]);
    BOOST_CHECK(tangents[0] != tangents[1]);
    BOOST_CHECK(tangents[2] == tangents[4]);

    corners[5].uv = { 1.0F, 0.0F };
    tangents = tangentsOf(corners);
    BOOST_CHECK_EQUAL(tangents[0].w, 1.0F);
    BOOST_CHECK_EQUAL(tangents[3].w, -1.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
