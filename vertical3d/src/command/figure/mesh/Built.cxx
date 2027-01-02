/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Built.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/scene/item/flat/Region.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace brep = v3d::brep;

glm::vec2 moved(const glm::mat3& by, const glm::vec2& point) {
    return { by * glm::vec3(point, 1.0F) };
}

/**
 * From where on its image a point of a region is, with v running up, to where it is on the slot's
 * joint.
 **/
glm::mat3 covering(const scene::item::flat::Region& region) {
    const float turn = glm::radians(region.rotation);
    const glm::vec2 size = region.size * region.scale;
    const glm::vec2 x = glm::vec2(std::cos(turn), std::sin(turn)) * size.x;
    const glm::vec2 y = glm::vec2(-std::sin(turn), std::cos(turn)) * size.y;
    return { glm::vec3(x, 0.0F), glm::vec3(y, 0.0F), glm::vec3(region.translation - ((x + y) * 0.5F), 1.0F) };
}

/**
 * Work out what a tracing leaves out: a mesh's points and UVs, one for each other, and the corners
 * of its triangles or of one face.
 **/
std::expected<Tracing, v3d::type::Failure> completed(const scene::item::flat::Region& region, const Tracing& tracing) {
    Tracing made = tracing;
    const glm::mat3 cover = covering(region);
    if (made.points.empty() && made.uvs.empty()) {
        if (!made.triangles.empty()) {
            return v3d::type::fail("points are given with triangles, and there were none");
        }
        made.uvs = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } };
        made.triangles = { 0, 1, 2, 0, 2, 3 };
    }
    if (made.points.empty()) {
        for (const glm::vec2& uv : made.uvs) {
            made.points.push_back(moved(cover, uv));
        }
    } else if (made.uvs.empty()) {
        if (glm::determinant(cover) == 0.0F) {
            return v3d::type::fail("UVs are given with the points for a region that is scaled to nothing");
        }
        const glm::mat3 back = glm::inverse(cover);
        for (const glm::vec2& point : made.points) {
            made.uvs.push_back(moved(back, point));
        }
    }
    if (made.points.size() != made.uvs.size()) {
        return v3d::type::fail("there are " + std::to_string(made.points.size()) + " points and " + std::to_string(made.uvs.size()) + " UVs");
    }
    if (made.triangles.size() % 3 != 0) {
        return v3d::type::fail("a triangle has three points, and " + std::to_string(made.triangles.size()) + " numbers do not make whole triangles");
    }
    if (made.points.size() < 3) {
        return v3d::type::fail("a mesh has at least three points");
    }
    return made;
}

/**
 * Turn the corners of one face to run counter-clockwise.
 **/
void turn(const std::vector<glm::vec2>& points, std::vector<std::uint32_t>* face) {
    float area = 0.0F;
    for (std::size_t corner = 0; corner < face->size(); corner++) {
        const glm::vec2& from = points[(*face)[corner]];
        const glm::vec2& to = points[(*face)[(corner + 1) % face->size()]];
        area += (from.x * to.y) - (to.x * from.y);
    }
    if (area < 0.0F) {
        std::ranges::reverse(*face);
    }
}

/**
 * The geometry of a tracing that is complete. Each point is the vertex of the same number.
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> of(const Tracing& tracing) {
    std::vector<std::vector<std::uint32_t>> faces;
    if (tracing.triangles.empty()) {
        std::vector<std::uint32_t>& outline = faces.emplace_back();
        for (std::size_t point = 0; point < tracing.points.size(); point++) {
            outline.push_back(static_cast<std::uint32_t>(point));
        }
    }
    for (std::size_t first = 0; first < tracing.triangles.size(); first += 3) {
        faces.push_back({ tracing.triangles[first], tracing.triangles[first + 1], tracing.triangles[first + 2] });
    }
    brep::build::Polygons polygons;
    for (const glm::vec2& point : tracing.points) {
        polygons.points.emplace_back(point, 0.0F);
    }
    std::set<std::uint32_t> used;
    std::vector<glm::vec2> uvs;
    for (std::vector<std::uint32_t>& face : faces) {
        for (const std::uint32_t point : face) {
            if (point >= tracing.points.size()) {
                return v3d::type::fail("a triangle names point " + std::to_string(point) + ", and the last is " + std::to_string(tracing.points.size() - 1));
            }
        }
        turn(tracing.points, &face);
        polygons.counts.push_back(static_cast<std::uint32_t>(face.size()));
        for (const std::uint32_t point : face) {
            polygons.indices.push_back(point);
            uvs.push_back(tracing.uvs[point]);
            used.insert(point);
        }
    }
    if (used.size() != tracing.points.size()) {
        return v3d::type::fail("each point is in a triangle, and " + std::to_string(tracing.points.size() - used.size()) + " are in none");
    }
    polygons.corners.push_back({ .name = std::string(brep::Attributes::UV), .domain = brep::Domain::Corner, .type = brep::Type::Uv, .values = uvs });
    return brep::build::mesh(polygons, { .winding = brep::build::Winding::CounterClockwise, .weld = false })
        .and_then([](const brep::build::Built& mesh) -> std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> {
            if (mesh.skipped > 0) {
                return v3d::type::fail("a triangle names one point twice");
            }
            return mesh.mesh;
        });
}

};  // namespace

/**
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> built(const scene::item::flat::Region& region, const Tracing& tracing) {
    return completed(region, tracing).and_then(of);
}

};  // namespace v3d::editor::command::figure::mesh
