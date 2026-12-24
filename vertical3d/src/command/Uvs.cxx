/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Uvs.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <expected>
#include <limits>
#include <optional>
#include <vector>

#include "Attribute.h"

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

namespace {

/**
 * How long the sum of some unit normals has to be for the faces to face one way.
 **/
constexpr float FACING = 1.0e-3F;

/**
 * How far from straight up or down, as the sine of the angle, the y axis can run up the texture.
 **/
constexpr float LEVEL = 1.0e-3F;

/**
 * @return the direction of the average of some faces' normals, or nothing when they cancel out
 **/
std::optional<glm::vec3> facing(const v3d::brep::BRep& mesh, const std::vector<v3d::brep::Index>& faces) {
    glm::vec3 sum(0.0F);
    for (const v3d::brep::Index face : faces) {
        sum += v3d::brep::newellNormal(mesh, face);
    }
    if (glm::length(sum) < FACING) {
        return std::nullopt;
    }
    return glm::normalize(sum);
}

/**
 * @return the direction that runs right across the texture for faces seen against their normal
 **/
glm::vec3 rightOf(const glm::vec3& normal) {
    glm::vec3 up(0.0F, 1.0F, 0.0F);
    if (std::hypot(normal.x, normal.z) < LEVEL) {
        up = glm::vec3(0.0F, 0.0F, normal.y > 0.0F ? 1.0F : -1.0F);
    }
    return glm::normalize(glm::cross(up, normal));
}

/**
 * Lay some faces of one mesh flat in a rectangle.
 *
 * @return whether a coordinate changed, or why none could
 **/
std::expected<bool, v3d::type::Failure> project(v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& faces, const UvRect& rect) {
    const std::optional<glm::vec3> normal = facing(*mesh, faces);
    if (!normal) {
        return v3d::type::fail("the faces have no one side to be seen from");
    }
    const glm::vec3 right = rightOf(*normal);
    const glm::vec3 up = glm::cross(*normal, right);
    std::vector<v3d::brep::Index> corners;
    std::vector<glm::vec2> seen;
    glm::vec2 least(std::numeric_limits<float>::infinity());
    glm::vec2 most(-std::numeric_limits<float>::infinity());
    for (const v3d::brep::Index face : faces) {
        for (const v3d::brep::Index corner : v3d::brep::faceLoop(*mesh, face)) {
            const glm::vec3 point = mesh->vertex(mesh->edge(corner)->vertex())->point();
            const glm::vec2 at(glm::dot(point, right), glm::dot(point, up));
            corners.push_back(corner);
            seen.push_back(at);
            least = glm::min(least, at);
            most = glm::max(most, at);
        }
    }

    v3d::brep::Attributes& attributes = mesh->attributes();
    const v3d::brep::Layer* const layer = attributes.find(v3d::brep::Attributes::UV);
    if (layer != nullptr && (layer->domain != v3d::brep::Domain::Corner || layer->type != v3d::brep::Type::Uv)) {
        return v3d::type::fail("the mesh's uv attribute is not a texture coordinate on corners");
    }
    if (layer == nullptr) {
        const std::expected<v3d::brep::Layer*, v3d::type::Failure> made =
            attributes.add(v3d::brep::Attributes::UV, v3d::brep::Domain::Corner, v3d::brep::Type::Uv, mesh->edgeCount());
        if (!made) {
            return std::unexpected(made.error());
        }
    }
    std::vector<glm::vec2>& uvs = *attributes.values<glm::vec2>(v3d::brep::Attributes::UV);
    bool changed = layer == nullptr;
    for (std::size_t each = 0; each < corners.size(); each++) {
        const glm::vec2 uv = rect.min + ((rect.max - rect.min) * ((seen[each] - least) / (most - least)));
        changed = changed || uvs[corners[each]] != uv;
        uvs[corners[each]] = uv;
    }
    if (changed) {
        mesh->touch();
    }
    return changed;
}

};  // namespace

/**
 **/
Assigned projectUvs(const boost::shared_ptr<scene::Scene>& scene, const UvRect& rect) {
    const glm::vec2 size = rect.max - rect.min;
    if (!std::isfinite(size.x) || !std::isfinite(size.y) || size.x <= 0.0F || size.y <= 0.0F) {
        return v3d::type::fail("the rectangle's max is above and to the right of its min");
    }
    return assign(scene, scene::item::Component::Face, "project uvs",
        [&rect](v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& faces) { return project(mesh, faces, rect); });
}

};  // namespace v3d::editor::command
