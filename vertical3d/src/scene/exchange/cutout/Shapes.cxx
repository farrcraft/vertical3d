/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shapes.h"

#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Influence.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "Bound.h"
#include "Joints.h"
#include "Laid.h"
#include "Names.h"
#include "Pictures.h"
#include "Points.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

namespace attachment = v3d::animation::rig::attachment;
namespace brep = v3d::brep;

/**
 * Give a geometry a weight group for each joint its points are bound to.
 * @param of the point each vertex is
 **/
Bound bindTo(const boost::shared_ptr<brep::BRep>& geometry, const Points& points, const std::vector<std::uint32_t>& of, const Joints& joints) {
    Bound made{ .geometry = geometry };
    if (points.binds.empty()) {
        return made;
    }
    for (const Points::Vertices::Bind& each : points.binds) {
        made.binds.push_back({ .group = joints.names[each.joint], .joint = joints.ids[each.joint], .matrix = each.matrix });
        geometry->groups().push_back(joints.names[each.joint]);
    }
    std::vector<brep::weight::Influences> weights(of.size());
    for (std::size_t vertex = 0; vertex < of.size(); vertex++) {
        // the shares and the binds are both in the order of the joints
        for (const Points::Vertices::Influence& share : points.shares[of[vertex]]) {
            const auto group = std::ranges::find(points.binds, share.joint, &Points::Vertices::Bind::joint);
            weights[vertex].push_back({ .group = static_cast<brep::Index>(group - points.binds.begin()), .weight = share.weight });
        }
    }
    // the geometry is new, so nothing else has the name
    if (const auto layer = geometry->attributes().add(brep::Attributes::WEIGHTS, brep::Domain::Point, brep::Type::Weights, weights.size())) {
        (*layer)->values = std::move(weights);
    }
    geometry->touch();
    return made;
}

/**
 * Build faces whose points stay as they are numbered.
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> built(const brep::build::Polygons& polygons, brep::build::Winding winding) {
    const auto made = brep::build::mesh(polygons, { .winding = winding, .weld = false });
    if (!made) {
        return v3d::type::fail("cannot be built: " + made.error().reason);
    }
    return made->mesh;
}

};  // namespace

/**
 **/
std::expected<Bound, v3d::type::Failure> meshOf(const attachment::Mesh& mesh, const Points& points, const Joints& joints, const Pictures::Stretch& stretch,
    bool* split) {
    const Laid laid = Laid::of(mesh.triangles, std::min(points.positions.size(), mesh.uvs.size()));
    *split = laid.split;
    if (laid.triangles.empty()) {
        return v3d::type::fail("has no triangles");
    }
    brep::build::Polygons polygons;
    for (const std::uint32_t point : laid.points) {
        polygons.points.emplace_back(points.positions[point], 0.0F);
    }
    std::vector<glm::vec2> uvs;
    for (const Laid::Triangle& triangle : laid.triangles) {
        polygons.counts.push_back(3);
        for (const std::uint32_t point : triangle) {
            const glm::vec2 uv = (mesh.uvs[laid.points[point]] * stretch.scale) + stretch.offset;
            polygons.indices.push_back(point);
            uvs.emplace_back(uv.x, 1.0F - uv.y);
        }
    }
    polygons.corners.push_back({ .name = std::string(brep::Attributes::UV), .domain = brep::Domain::Corner, .type = brep::Type::Uv, .values = std::move(uvs) });
    const auto geometry = built(polygons, brep::build::Winding::CounterClockwise);
    if (!geometry) {
        return std::unexpected(geometry.error());
    }
    Bound made = bindTo(*geometry, points, laid.points, joints);

    std::vector<std::string> names = mesh.targetNames;
    names.resize(mesh.targets.size());
    std::vector<std::string> numbered;  // a target's number is no loss
    names = distinct("target", names, "", &numbered);
    for (std::size_t target = 0; target < mesh.targets.size(); target++) {
        deform::PerPoint offsets;
        for (const std::uint32_t point : laid.points) {
            offsets.emplace_back(point < mesh.targets[target].size() ? points.offset(mesh.targets[target][point]) : glm::vec2(0.0F), 0.0F);
        }
        if (const auto added = deform::addTarget(made.geometry.get(), names[target], offsets); !added) {
            return v3d::type::fail("has a target that cannot be used: " + added.error().reason);
        }
    }
    made.geometry->touch();
    return made;
}

/**
 **/
std::expected<Bound, v3d::type::Failure> polygonOf(const Points& points, const Joints& joints) {
    brep::build::Polygons polygons;
    std::vector<std::uint32_t> of(points.positions.size());
    std::iota(of.begin(), of.end(), 0U);
    for (const glm::vec2& point : points.positions) {
        polygons.points.emplace_back(point, 0.0F);
    }
    polygons.counts.push_back(static_cast<std::uint32_t>(of.size()));
    polygons.indices = of;
    // this winding is the one that leaves the order as it is
    return built(polygons, brep::build::Winding::Clockwise).transform([&](const boost::shared_ptr<brep::BRep>& geometry) {
        return bindTo(geometry, points, of, joints);
    });
}

/**
 **/
item::flat::outline::Path pathOf(const attachment::Path& path, const Points& points, const Joints& joints) {
    v3d::curve::Bezier bezier;
    for (std::size_t control = 0; control + 2 < points.positions.size(); control += item::flat::outline::Path::CONTROLS) {
        bezier.points.push_back({ .position = glm::vec3(points.positions[control + 1], 0.0F), .left = glm::vec3(points.positions[control], 0.0F),
            .right = glm::vec3(points.positions[control + 2], 0.0F), .leftType = v3d::curve::Handle::Free, .rightType = v3d::curve::Handle::Free });
    }
    item::flat::outline::Path made{ .curve = { .shape = bezier, .closed = path.closed }, .constantSpeed = path.constantSpeed };
    for (const Points::Vertices::Bind& bind : points.binds) {
        made.binds.push_back({ .joint = joints.ids[bind.joint], .matrix = bind.matrix });
    }
    if (made.binds.empty()) {
        return made;
    }
    for (const Points::Shares& shares : points.shares) {
        std::vector<item::flat::outline::Path::Influence>& control = made.influences.emplace_back();
        for (const Points::Vertices::Influence& share : shares) {
            control.push_back({ .joint = joints.ids[share.joint], .weight = share.weight });
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::cutout
