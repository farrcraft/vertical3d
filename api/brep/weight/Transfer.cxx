/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transfer.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Surface.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/internal/Editor.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Groups.h"
#include "Influence.h"
#include "Lists.h"
#include "Taken.h"
#include "Within.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep::weight {

namespace {

/**
 * The surface of a mesh that weights are taken from, or why none can be.
 **/
std::expected<Surface, v3d::type::Failure> sourceOf(const BRep& from) {
    const Layer* layer = from.attributes().find(Attributes::WEIGHTS);
    if (layer != nullptr && layer->type != Type::Weights) {
        return v3d::type::fail("the other mesh's weights attribute is of another type");
    }
    Surface surface(from);
    if (surface.empty()) {
        return v3d::type::fail("the other mesh has no face to take weights from");
    }
    return surface;
}

/**
 * For each group of the other mesh, the group that takes its weights, or why the pairs cannot be
 * used.
 **/
std::expected<std::vector<std::optional<Index>>, v3d::type::Failure> takersOf(const BRep& mesh, const BRep& from, const std::vector<Within::Pair>& pairs) {
    std::vector<std::optional<Index>> takers(from.groups().size());
    for (const Within::Pair& pair : pairs) {
        if (pair.own >= mesh.groups().size()) {
            return v3d::type::fail("the mesh has no weight group " + std::to_string(pair.own));
        }
        if (pair.other >= takers.size()) {
            return v3d::type::fail("the other mesh has no weight group " + std::to_string(pair.other));
        }
        if (takers[pair.other]) {
            return v3d::type::fail("weight group " + from.groups()[pair.other] + " of the other mesh is in two pairs");
        }
        takers[pair.other] = pair.own;
    }
    return takers;
}

/**
 * A list of the other mesh's groups as a list of the groups that take their weights.
 **/
Influences taken(const Influences& list, const std::vector<std::optional<Index>>& takers) {
    Influences made;
    float most = 1.0F;
    for (const Influence& influence : list) {
        if (!takers[influence.group]) {
            continue;
        }
        auto into = std::ranges::find(made, *takers[influence.group], &Influence::group);
        if (into == made.end()) {
            into = made.insert(made.end(), { .group = *takers[influence.group], .weight = 0.0F });
        }
        into->weight += influence.weight;
        most = std::max(most, into->weight);
    }
    for (Influence& influence : made) {
        influence.weight /= most;
    }
    std::ranges::sort(made, std::ranges::less{}, &Influence::group);
    return made;
}

/**
 * The lines of a mesh's outlines: each side of a face that no other face has.
 **/
std::vector<std::array<glm::vec3, 2>> outlinesOf(const BRep& mesh) {
    std::vector<std::array<glm::vec3, 2>> lines;
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        // a half edge names only the vertex it ends at, and the next one starts there
        const HalfEdge& next = *mesh.edge(mesh.edge(edge)->next());
        if (next.pair() == INVALID_ID) {
            lines.push_back({ mesh.vertex(mesh.edge(edge)->vertex())->point(), mesh.vertex(next.vertex())->point() });
        }
    }
    return lines;
}

/**
 * How far a place is from a line between two others.
 **/
float distanceTo(const std::array<glm::vec3, 2>& line, const glm::vec3& place) {
    const glm::vec3 way = line[1] - line[0];
    const float square = glm::dot(way, way);
    const float share = square > 0.0F ? std::clamp(glm::dot(place - line[0], way) / square, 0.0F, 1.0F) : 0.0F;
    return glm::distance(line[0] + way * share, place);
}

/**
 * The longest side of the box round some points.
 **/
float longestSide(const std::vector<glm::vec3>& points) {
    glm::vec3 low = points.front();
    glm::vec3 high = points.front();
    for (const glm::vec3& point : points) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    const glm::vec3 size = high - low;
    return std::max({ size.x, size.y, size.z });
}

};  // namespace

/**
 **/
Assigned transfer(BRep& mesh, const std::vector<Index>& points, const BRep& from, const glm::mat4& toSource, const std::vector<Index>& locked) {
    if (const auto checked = internal::Editor::of(&mesh, points, locked); !checked) {
        return std::unexpected(checked.error());
    }
    const std::expected<Surface, v3d::type::Failure> surface = sourceOf(from);
    if (!surface) {
        return std::unexpected(surface.error());
    }

    // every list is read before a group is added, since the two meshes may be one
    std::vector<Influences> made(points.size());
    if (const std::vector<Influences>* lists = from.attributes().values<Influences>(Attributes::WEIGHTS)) {
        for (std::size_t entry = 0; entry < points.size(); entry++) {
            const glm::vec3 place(toSource * glm::vec4(mesh.vertex(points[entry])->point(), 1.0F));
            made[entry] = mixed(*lists, surface->nearest(place));
        }
    }
    std::vector<Index> places;
    bool added = false;
    // a mesh that takes weights from itself has every name, so its list is not added to here
    const std::vector<std::string>& names = from.groups();
    for (const std::string& name : names) {
        const std::optional<Index> own = groupNamed(mesh, name);
        if (own) {
            places.push_back(*own);
            continue;
        }
        const std::expected<Index, v3d::type::Failure> place = addGroup(mesh, name);
        if (!place) {
            return std::unexpected(place.error());
        }
        places.push_back(*place);
        added = true;
    }
    for (Influences& list : made) {
        for (Influence& influence : list) {
            influence.group = places[influence.group];
        }
        std::ranges::sort(list, std::ranges::less{}, &Influence::group);
    }

    // made after the groups are added, so that it holds them
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    for (std::size_t entry = 0; entry < points.size(); entry++) {
        made[entry] = editor->merged(editor->held(points[entry]), made[entry], std::nullopt);
    }
    return editor->write(made).transform([added](bool changed) { return changed || added; });
}

/**
 **/
std::expected<Taken, v3d::type::Failure> transferWithin(BRep& mesh, const std::vector<Index>& points, const BRep& from, const Within& within,
    const std::vector<Index>& locked) {
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    if (!std::isfinite(within.distance) || within.distance < 0.0F) {
        return v3d::type::fail("the distance is not a number of 0 or more");
    }
    const std::expected<std::vector<std::optional<Index>>, v3d::type::Failure> takers = takersOf(mesh, from, within.groups);
    if (!takers) {
        return std::unexpected(takers.error());
    }
    const std::expected<Surface, v3d::type::Failure> surface = sourceOf(from);
    if (!surface) {
        return std::unexpected(surface.error());
    }

    const std::vector<glm::vec3>& positions = surface->positions();
    const float same = longestSide(positions) * Within::SAME_PLACE;
    const float reach = std::max(within.distance, same);
    const std::vector<std::array<glm::vec3, 2>> outlines = outlinesOf(from);
    const std::vector<Influences>* lists = from.attributes().values<Influences>(Attributes::WEIGHTS);
    Taken result;
    std::vector<Influences> made;
    made.reserve(points.size());
    for (const Index point : points) {
        const Influences& held = editor->held(point);
        const glm::vec3 place(within.toSource * glm::vec4(mesh.vertex(point)->point(), 1.0F));
        std::vector<Attributes::Weight> shares = surface->nearest(place);
        glm::vec3 nearest(0.0F);
        for (const Attributes::Weight& share : shares) {
            nearest += positions[share.part] * share.weight;
        }
        // a place that is not a number is near nothing
        if (shares.empty() || !(glm::distance(nearest, place) <= reach)) {
            made.push_back(held);
            continue;
        }
        result.held.push_back(point);
        const auto partner = std::ranges::find_if(shares, [&](const Attributes::Weight& share) { return glm::distance(positions[share.part], place) <= same; });
        if (partner != shares.end()) {
            shares = { { .part = partner->part, .weight = 1.0F } };
        } else {
            const bool onOutline = std::ranges::any_of(outlines, [&](const std::array<glm::vec3, 2>& line) { return distanceTo(line, place) <= same; });
            if (onOutline) {
                result.unpaired.push_back(point);
            }
        }
        const Influences given = lists == nullptr ? Influences{} : taken(mixed(*lists, shares), *takers);
        made.push_back(editor->merged(held, given, std::nullopt));
        if (made.back() != held) {
            result.changed.push_back(point);
        }
    }
    if (const Assigned written = editor->write(made); !written) {
        return std::unexpected(written.error());
    }
    return result;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - from one group, to the other
Assigned mirror(BRep& mesh, const std::vector<Index>& points, Index from, Index to, const v3d::type::geometry::Plane& plane,
    const std::vector<Index>& locked) {
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    if (const auto free = editor->changeable(to); !free) {
        return std::unexpected(free.error());
    }
    if (from >= mesh.groups().size()) {
        return v3d::type::fail("the mesh has no weight group " + std::to_string(from));
    }
    const glm::vec3 normal = plane.normal();
    const float square = glm::dot(normal, normal);
    if (!(square > 0.0F)) {
        return v3d::type::fail("the mirror plane has no normal");
    }
    const Surface surface(mesh);
    if (surface.empty()) {
        return v3d::type::fail("the mesh has no face to mirror weights on");
    }
    const std::vector<Influences>* lists = mesh.attributes().values<Influences>(Attributes::WEIGHTS);
    if (lists == nullptr) {
        return false;
    }
    std::vector<Influences> made;
    made.reserve(points.size());
    for (const Index point : points) {
        const glm::vec3 position = mesh.vertex(point)->point();
        const glm::vec3 across = position - normal * (2.0F * plane.signedDistance(position) / square);
        Influences image;
        for (const Influence& influence : mixed(*lists, surface.nearest(across))) {
            if (influence.group == from) {
                image.push_back({ .group = to, .weight = influence.weight });
            }
        }
        made.push_back(editor->merged((*lists)[point], image, to));
    }
    return editor->write(made);
}

};  // namespace v3d::brep::weight
