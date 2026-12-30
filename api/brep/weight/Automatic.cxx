/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Automatic.h"

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/internal/Cells.h>
#include <api/brep/weight/internal/Editor.h>
#include <api/brep/weight/internal/Paths.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Bones.h"
#include "Influence.h"
#include "Spread.h"
#include "Weighed.h"

#include <glm/vec3.hpp>

namespace v3d::brep::weight {

namespace {

bool finite(const glm::vec3& place) {
    return std::isfinite(place.x) && std::isfinite(place.y) && std::isfinite(place.z);
}

/**
 * Whether the joints and the settings can be used, or what is wrong with them.
 **/
std::expected<void, v3d::type::Failure> checked(const BRep& mesh, const std::vector<Bones>& joints, const Spread& spread) {
    if (spread.resolution < 1 || spread.resolution > Spread::GREATEST_RESOLUTION) {
        return v3d::type::fail("the grid's resolution is " + std::to_string(spread.resolution) + ": expected 1 to " +
            std::to_string(Spread::GREATEST_RESOLUTION));
    }
    if (!std::isfinite(spread.falloff) || spread.falloff <= 0.0F) {
        return v3d::type::fail("the falloff is not a number above 0");
    }
    if (spread.least && (!std::isfinite(*spread.least) || *spread.least <= 0.0F)) {
        return v3d::type::fail("the least distance is not a number above 0");
    }
    std::vector<bool> taken(mesh.groups().size(), false);
    for (const Bones& joint : joints) {
        if (joint.group >= taken.size()) {
            return v3d::type::fail("the mesh has no weight group " + std::to_string(joint.group));
        }
        if (taken[joint.group]) {
            return v3d::type::fail("two joints have the weight group " + mesh.groups()[joint.group]);
        }
        taken[joint.group] = true;
        const bool placed = std::ranges::all_of(joint.segments, [](const Bones::Segment& bone) { return finite(bone.start) && finite(bone.end); });
        if (!placed) {
            return v3d::type::fail("a bone of the joint of weight group " + mesh.groups()[joint.group] + " has a place that is not finite");
        }
    }
    return {};
}

/**
 * The share of a point each joint has, which sum to one.
 *
 * @param joints the joints
 * @param distances each joint's distance, or nothing where it does not reach the point
 * @param spread how distances become shares
 * @param least the least distance, in the unit the distances are in
 * @return the shares in group order, or none when no joint reaches the point
 **/
Influences shared(const std::vector<const Bones*>& joints, const std::vector<std::optional<double>>& distances, const Spread& spread, double least) {
    std::optional<double> nearest;
    for (const std::optional<double>& distance : distances) {
        if (distance) {
            nearest = std::min(nearest.value_or(*distance), *distance);
        }
    }
    Influences shares;
    if (!nearest) {
        return shares;
    }
    double sum = 0.0;
    std::vector<double> kept;
    for (std::size_t joint = 0; joint < joints.size(); joint++) {
        if (!distances[joint]) {
            continue;
        }
        const double share = std::pow(std::max(*nearest, least) / std::max(*distances[joint], least), static_cast<double>(spread.falloff));
        if (share >= SMALLEST_SHARE) {
            shares.push_back({ .group = joints[joint]->group, .weight = 0.0F });
            kept.push_back(share);
            sum += share;
        }
    }
    for (std::size_t entry = 0; entry < shares.size(); entry++) {
        shares[entry].weight = static_cast<float>(kept[entry] / sum);
    }
    std::ranges::sort(shares, {}, &Influence::group);
    return shares;
}

/**
 * Where a mesh's points are, or why its points cannot be weighed.
 **/
std::expected<std::vector<glm::vec3>, v3d::type::Failure> positionsOf(const BRep& mesh) {
    std::vector<glm::vec3> positions;
    positions.reserve(mesh.vertexCount());
    for (Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        positions.push_back(mesh.vertex(vertex)->point());
        if (!finite(positions.back())) {
            return v3d::type::fail("vertex " + std::to_string(vertex) + " is at a place that is not finite");
        }
    }
    return positions;
}

/**
 * The grid a mesh is weighed through, or why it has none.
 **/
std::expected<internal::Cells, v3d::type::Failure> gridOf(const BRep& mesh, const std::vector<glm::vec3>& positions, const Spread& spread) {
    std::vector<internal::Cells::Triangle> triangles;
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const std::vector<internal::Cells::Triangle> cut = triangulateFace(mesh, face);
        triangles.insert(triangles.end(), cut.begin(), cut.end());
    }
    if (triangles.empty()) {
        return v3d::type::fail("the mesh has no face to weigh points through");
    }
    const bool together = std::ranges::all_of(positions, [&positions](const glm::vec3& position) { return position == positions.front(); });
    if (together) {
        return v3d::type::fail("the mesh has no size, since every point is in one place");
    }
    return internal::Cells(positions, triangles, spread.resolution);
}

/**
 * The weights a point has once its joints share it.
 *
 * @param held the weights it has
 * @param shares the joints' shares, which sum to one
 * @param editor which groups are locked
 * @param changes for each group, whether it is a joint's that shares the point
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - what the point has, then what it is given
Influences given(const Influences& held, Influences shares, const internal::Editor& editor, const std::vector<bool>& changes) {
    float left = 1.0F;
    Influences stays;
    for (const Influence& influence : held) {
        if (editor.isLocked(influence.group)) {
            left -= influence.weight;
        }
        if (!changes[influence.group]) {
            stays.push_back(influence);
        }
    }
    for (Influence& influence : shares) {
        influence.weight *= left;
    }
    // where the locked groups leave nothing, no joint has a share
    std::erase_if(shares, [](const Influence& influence) { return influence.weight <= 0.0F; });
    shares.insert(shares.end(), stays.begin(), stays.end());
    std::ranges::sort(shares, {}, &Influence::group);
    return shares;
}

};  // namespace

/**
 **/
std::expected<Weighed, v3d::type::Failure> automatic(BRep& mesh, const std::vector<Index>& points, const std::vector<Bones>& joints,
    const Spread& spread, const std::vector<Index>& locked) {
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    if (const auto usable = checked(mesh, joints, spread); !usable) {
        return std::unexpected(usable.error());
    }
    std::vector<const Bones*> free;
    std::vector<bool> changes(mesh.groups().size(), false);
    for (const Bones& joint : joints) {
        if (!editor->isLocked(joint.group)) {
            free.push_back(&joint);
            changes[joint.group] = true;
        }
    }
    if (free.empty()) {
        return v3d::type::fail("there is no joint whose weight group can change");
    }
    const auto positions = positionsOf(mesh);
    if (!positions) {
        return std::unexpected(positions.error());
    }
    const auto cells = gridOf(mesh, *positions, spread);
    if (!cells) {
        return std::unexpected(cells.error());
    }

    Weighed result;
    internal::Paths paths(&*cells);
    std::vector<std::vector<std::optional<double>>> distances(points.size(), std::vector<std::optional<double>>(free.size()));
    for (std::size_t joint = 0; joint < free.size(); joint++) {
        std::vector<internal::Paths::Segment> bones;
        for (const Bones::Segment& bone : free[joint]->segments) {
            bones.push_back({ cells->toGrid(bone.start), cells->toGrid(bone.end) });
        }
        if (!paths.from(bones)) {
            result.outside.push_back(free[joint]->group);
            continue;
        }
        for (std::size_t entry = 0; entry < points.size(); entry++) {
            distances[entry][joint] = paths.to(cells->toGrid((*positions)[points[entry]]));
        }
    }

    const double least = static_cast<double>(spread.least.value_or(cells->hasInside() ? Spread::LEAST : Spread::LEAST_FLAT)) * spread.resolution;
    std::vector<Influences> made;
    made.reserve(points.size());
    for (std::size_t entry = 0; entry < points.size(); entry++) {
        const Influences& held = editor->held(points[entry]);
        const Influences shares = shared(free, distances[entry], spread, least);
        if (shares.empty()) {
            result.unweighed.push_back(points[entry]);
        }
        made.push_back(shares.empty() ? held : given(held, shares, *editor, changes));
    }
    const Assigned written = editor->write(made);
    if (!written) {
        return std::unexpected(written.error());
    }
    result.changed = *written;
    return result;
}

};  // namespace v3d::brep::weight
