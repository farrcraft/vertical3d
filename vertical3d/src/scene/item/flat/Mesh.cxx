/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mesh.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat {

namespace {

using Checked = std::expected<void, v3d::type::Failure>;

/**
 * How many points the engine needs for a geometry, which is one for each UV a point has.
 **/
std::size_t numbered(const v3d::brep::BRep& mesh, const std::vector<glm::vec2>& uvs) {
    std::set<std::tuple<v3d::brep::Index, float, float>> points;
    for (v3d::brep::Index corner = 0; corner < mesh.edgeCount(); corner++) {
        points.insert({ mesh.edge(corner)->vertex(), uvs[corner].x, uvs[corner].y });
    }
    return points.size();
}

/**
 * Whether a geometry is sound, flat, and has a UV on each corner.
 **/
Checked checkGeometry(const v3d::brep::BRep& mesh) {
    if (mesh.faceCount() == 0) {
        return v3d::type::fail("has no faces");
    }
    if (const auto sound = mesh.validate(); !sound) {
        return v3d::type::fail("has geometry that is not sound: " + sound.error().reason);
    }
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        const glm::vec3 point = mesh.vertex(id)->point();
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.z != 0.0F) {
            return v3d::type::fail("has a point that is not in the figure's plane");
        }
    }
    const v3d::brep::Layer* const layer = mesh.attributes().find(v3d::brep::Attributes::UV);
    const std::vector<glm::vec2>* const uvs = mesh.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    if (layer == nullptr || uvs == nullptr || layer->domain != v3d::brep::Domain::Corner) {
        return v3d::type::fail("has no UVs");
    }
    const bool finite = std::ranges::all_of(*uvs, [](const glm::vec2& uv) { return std::isfinite(uv.x) && std::isfinite(uv.y); });
    if (!finite) {
        return v3d::type::fail("has a UV that is not finite");
    }
    // a mesh with no more corners than this has no more points either
    if (mesh.vertexCount() > Mesh::MOST || (mesh.edgeCount() > Mesh::MOST && numbered(mesh, *uvs) > Mesh::MOST)) {
        return v3d::type::fail("has more than " + std::to_string(Mesh::MOST) + " points");
    }
    return {};
}

/**
 * Whether a matrix moves points within the plane and can be undone.
 **/
bool placing(const glm::mat3& matrix) {
    for (int column = 0; column < 3; column++) {
        if (!std::isfinite(matrix[column].x) || !std::isfinite(matrix[column].y) || matrix[column].z != (column == 2 ? 1.0F : 0.0F)) {
            return false;
        }
    }
    const float area = glm::determinant(matrix);
    return std::isfinite(area) && area != 0.0F;
}

/**
 * Whether each bind is of a group the geometry has, with one joint for a group and one group for a
 * joint.
 **/
Checked checkBinds(const std::vector<Mesh::Bind>& binds, const std::vector<std::string>& groups) {
    std::set<std::string> bound;
    std::set<std::int64_t> joints;
    for (const Mesh::Bind& bind : binds) {
        if (std::ranges::find(groups, bind.group) == groups.end()) {
            return v3d::type::fail("binds the weight group '" + bind.group + "', which it does not have");
        }
        if (!bound.insert(bind.group).second || !joints.insert(bind.joint).second) {
            return v3d::type::fail("binds a weight group or a joint twice");
        }
        if (!placing(bind.matrix)) {
            return v3d::type::fail("binds the weight group '" + bind.group + "' with a matrix that cannot be used");
        }
    }
    return {};
}

};  // namespace

/**
 **/
Checked Mesh::check() const {
    if (!geometry) {
        return v3d::type::fail("has no geometry");
    }
    if (!std::isfinite(colour.r) || !std::isfinite(colour.g) || !std::isfinite(colour.b) || !std::isfinite(colour.a)) {
        return v3d::type::fail("has a colour that is not finite");
    }
    if (shown >= images.size()) {
        return v3d::type::fail("has no image to show");
    }
    return checkGeometry(*geometry).and_then([this]() { return checkBinds(binds, geometry->groups()); });
}

};  // namespace v3d::editor::scene::item::flat
