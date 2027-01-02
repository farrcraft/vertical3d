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
#include <api/brep/weight/internal/Piece.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Bones.h"
#include "Influence.h"
#include "Part.h"
#include "Spread.h"
#include "Weighed.h"

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep::weight {

namespace {

bool finite(const glm::vec3& place) {
    return std::isfinite(place.x) && std::isfinite(place.y) && std::isfinite(place.z);
}

/**
 * Whether the settings can be used, or what is wrong with them.
 **/
std::expected<void, v3d::type::Failure> checked(const Spread& spread) {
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
    return {};
}

/**
 * Whether every bone has a place, or which joint has one that has not.
 **/
std::expected<void, v3d::type::Failure> checked(const std::vector<Part>& parts, const std::vector<std::vector<Bones::Segment>>& joints) {
    for (std::size_t joint = 0; joint < joints.size(); joint++) {
        const bool placed = std::ranges::all_of(joints[joint], [](const Bones::Segment& bone) { return finite(bone.start) && finite(bone.end); });
        if (placed) {
            continue;
        }
        // a person knows a joint by its group, so the first mesh that has one names it
        const auto named = std::ranges::find_if(parts, [joint](const Part& part) { return part.groups[joint].has_value(); });
        const std::string name = named == parts.end() ? "joint " + std::to_string(joint) :
            "the joint of weight group " + named->mesh->groups()[*named->groups[joint]];
        return v3d::type::fail("a bone of " + name + " has a place that is not finite");
    }
    return {};
}

/**
 * The share of a point each joint has, which sum to one.
 *
 * @param groups each joint's group, or nothing for one that has no share
 * @param distances each joint's distance, or nothing where it does not reach the point
 * @param spread how distances become shares
 * @param least the least distance, in the unit the distances are in
 * @return the shares in group order, or none when no joint reaches the point
 **/
Influences shared(const std::vector<std::optional<Index>>& groups, const std::vector<std::optional<double>>& distances, const Spread& spread, double least) {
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
    for (std::size_t joint = 0; joint < groups.size(); joint++) {
        if (!groups[joint] || !distances[joint]) {
            continue;
        }
        const double share = std::pow(std::max(*nearest, least) / std::max(*distances[joint], least), static_cast<double>(spread.falloff));
        if (share >= SMALLEST_SHARE) {
            shares.push_back({ .group = *groups[joint], .weight = 0.0F });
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
 * Where a mesh's points are in the space the meshes share, or why its points cannot be weighed.
 **/
std::expected<std::vector<glm::vec3>, v3d::type::Failure> positionsOf(const Part& part) {
    std::vector<glm::vec3> positions;
    positions.reserve(part.mesh->vertexCount());
    for (Index vertex = 0; vertex < part.mesh->vertexCount(); vertex++) {
        positions.emplace_back(part.placed * glm::vec4(part.mesh->vertex(vertex)->point(), 1.0F));
        if (!finite(positions.back())) {
            return v3d::type::fail("vertex " + std::to_string(vertex) + " is at a place that is not finite");
        }
    }
    return positions;
}

/**
 * A mesh ready to be weighed, or why it cannot be.
 *
 * @param part the mesh, and what is asked of it
 * @param joints how many joints there are
 **/
std::expected<internal::Piece, v3d::type::Failure> pieceOf(const Part& part, std::size_t joints) {
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(part.mesh, part.points, part.locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    if (part.groups.size() != joints) {
        return v3d::type::fail("there are " + std::to_string(part.groups.size()) + " weight groups for " + std::to_string(joints) + " joints");
    }
    const std::vector<std::string>& names = part.mesh->groups();
    std::vector<bool> taken(names.size(), false);
    std::vector<bool> changes(names.size(), false);
    std::vector<std::optional<Index>> free(joints);
    for (std::size_t joint = 0; joint < joints; joint++) {
        if (!part.groups[joint]) {
            continue;
        }
        const Index group = *part.groups[joint];
        if (group >= names.size()) {
            return v3d::type::fail("the mesh has no weight group " + std::to_string(group));
        }
        if (taken[group]) {
            return v3d::type::fail("two joints have the weight group " + names[group]);
        }
        taken[group] = true;
        if (!editor->isLocked(group)) {
            free[joint] = group;
            changes[group] = true;
        }
    }
    std::expected<std::vector<glm::vec3>, v3d::type::Failure> positions = positionsOf(part);
    if (!positions) {
        return std::unexpected(positions.error());
    }
    return internal::Piece{ .editor = *editor, .positions = std::move(*positions), .free = std::move(free), .changes = std::move(changes) };
}

/**
 * What comes before a reason that is about one mesh: its place among several, and nothing for one.
 **/
std::string prefix(const std::vector<Part>& parts, std::size_t place) {
    return parts.size() == 1 ? std::string() : "mesh " + std::to_string(place) + ": ";
}

/**
 * Every mesh ready to be weighed, or why one cannot be. With several, the reason says which.
 **/
std::expected<std::vector<internal::Piece>, v3d::type::Failure> piecesOf(const std::vector<Part>& parts, std::size_t joints) {
    std::vector<internal::Piece> pieces;
    pieces.reserve(parts.size());
    for (std::size_t place = 0; place < parts.size(); place++) {
        const bool again = std::any_of(parts.begin(), parts.begin() + static_cast<std::ptrdiff_t>(place),
            [&parts, place](const Part& before) { return before.mesh == parts[place].mesh; });
        if (again) {
            return v3d::type::fail(prefix(parts, place) + "the mesh is given twice");
        }
        std::expected<internal::Piece, v3d::type::Failure> piece = pieceOf(parts[place], joints);
        if (!piece) {
            return v3d::type::fail(prefix(parts, place) + piece.error().reason);
        }
        pieces.push_back(std::move(*piece));
    }
    bool any = false;
    for (std::size_t place = 0; place < parts.size(); place++) {
        const bool changes = std::ranges::any_of(pieces[place].free, [](const std::optional<Index>& group) { return group.has_value(); });
        if (!changes && !parts[place].points.empty()) {
            return v3d::type::fail(prefix(parts, place) + "there is no joint whose weight group can change");
        }
        any = any || changes;
    }
    if (!any) {
        return v3d::type::fail("there is no joint whose weight group can change");
    }
    return pieces;
}

/**
 * The grid the meshes are weighed through, or why there is none.
 **/
std::expected<internal::Cells, v3d::type::Failure> gridOf(const std::vector<Part>& parts, const std::vector<internal::Piece>& pieces, const Spread& spread) {
    std::vector<glm::vec3> positions;
    std::vector<internal::Cells::Triangle> triangles;
    for (std::size_t place = 0; place < parts.size(); place++) {
        const Index before = static_cast<Index>(positions.size());
        positions.insert(positions.end(), pieces[place].positions.begin(), pieces[place].positions.end());
        // a mirrored mesh is wound the other way round, and would cancel the inside of one it
        // overlaps
        const bool mirrored = glm::determinant(glm::mat3(parts[place].placed)) < 0.0F;
        for (Index face = 0; face < parts[place].mesh->faceCount(); face++) {
            for (const internal::Cells::Triangle& cut : triangulateFace(*parts[place].mesh, face)) {
                triangles.push_back({ before + cut[0], before + cut[mirrored ? 2 : 1], before + cut[mirrored ? 1 : 2] });
            }
        }
    }
    const std::string subject = parts.size() == 1 ? "the mesh has" : "the meshes have";
    if (triangles.empty()) {
        return v3d::type::fail(subject + " no face to weigh points through");
    }
    const bool together = std::ranges::all_of(positions, [&positions](const glm::vec3& position) { return position == positions.front(); });
    if (together) {
        return v3d::type::fail(subject + " no size, since every point is in one place");
    }
    return internal::Cells(positions, triangles, spread.resolution);
}

/**
 * Find how far each joint is from each mesh's points, and report the joints that are in no mesh.
 *
 * @param results what was done in each mesh, which gains the groups of the joints outside
 * @return the distances for each mesh
 **/
std::vector<internal::Piece::Distances> measured(const std::vector<Part>& parts, const std::vector<internal::Piece>& pieces,
    const std::vector<std::vector<Bones::Segment>>& joints, const internal::Cells& cells, std::vector<Weighed>* results) {
    std::vector<internal::Piece::Distances> distances;
    distances.reserve(parts.size());
    for (const Part& part : parts) {
        distances.emplace_back(part.points.size(), std::vector<std::optional<double>>(joints.size()));
    }
    internal::Paths paths(&cells);
    for (std::size_t joint = 0; joint < joints.size(); joint++) {
        const bool wanted = std::ranges::any_of(pieces, [joint](const internal::Piece& piece) { return piece.free[joint].has_value(); });
        if (!wanted) {
            continue;
        }
        std::vector<internal::Paths::Segment> bones;
        for (const Bones::Segment& bone : joints[joint]) {
            bones.push_back({ cells.toGrid(bone.start), cells.toGrid(bone.end) });
        }
        const bool inside = paths.from(bones);
        for (std::size_t place = 0; place < parts.size(); place++) {
            if (!pieces[place].free[joint]) {
                continue;
            }
            if (!inside) {
                (*results)[place].outside.push_back(*pieces[place].free[joint]);
                continue;
            }
            for (std::size_t entry = 0; entry < parts[place].points.size(); entry++) {
                distances[place][entry][joint] = paths.to(cells.toGrid(pieces[place].positions[parts[place].points[entry]]));
            }
        }
    }
    return distances;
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
    Part part{ .mesh = &mesh, .points = points, .locked = locked };
    std::vector<std::vector<Bones::Segment>> bones;
    for (const Bones& joint : joints) {
        part.groups.emplace_back(joint.group);
        bones.push_back(joint.segments);
    }
    return automatic({ part }, bones, spread).transform([](const std::vector<Weighed>& weighed) { return weighed.front(); });
}

/**
 **/
std::expected<std::vector<Weighed>, v3d::type::Failure> automatic(const std::vector<Part>& parts, const std::vector<std::vector<Bones::Segment>>& joints,
    const Spread& spread) {
    if (parts.empty()) {
        return v3d::type::fail("there is no mesh to weigh");
    }
    if (const auto usable = checked(spread); !usable) {
        return std::unexpected(usable.error());
    }
    std::expected<std::vector<internal::Piece>, v3d::type::Failure> pieces = piecesOf(parts, joints.size());
    if (!pieces) {
        return std::unexpected(pieces.error());
    }
    if (const auto usable = checked(parts, joints); !usable) {
        return std::unexpected(usable.error());
    }
    const auto cells = gridOf(parts, *pieces, spread);
    if (!cells) {
        return std::unexpected(cells.error());
    }

    std::vector<Weighed> results(parts.size());
    const std::vector<internal::Piece::Distances> distances = measured(parts, *pieces, joints, *cells, &results);
    const double least = static_cast<double>(spread.least.value_or(cells->hasInside() ? Spread::LEAST : Spread::LEAST_FLAT)) * spread.resolution;
    for (std::size_t place = 0; place < parts.size(); place++) {
        internal::Piece& piece = (*pieces)[place];
        const std::vector<Index>& points = parts[place].points;
        std::vector<Influences> made;
        made.reserve(points.size());
        for (std::size_t entry = 0; entry < points.size(); entry++) {
            const Influences& held = piece.editor.held(points[entry]);
            const Influences shares = shared(piece.free, distances[place][entry], spread, least);
            if (shares.empty()) {
                results[place].unweighed.push_back(points[entry]);
            }
            made.push_back(shares.empty() ? held : given(held, shares, piece.editor, piece.changes));
        }
        const Assigned written = piece.editor.write(made);
        if (!written) {
            return std::unexpected(written.error());
        }
        results[place].changed = *written;
    }
    return results;
}

};  // namespace v3d::brep::weight
