/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Edges.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace v3d::editor::scene::item::flat::outline {

namespace {

/**
 * The geometry whose edges an attachment numbers, or null for any but a mesh.
 **/
const v3d::brep::BRep* meshOf(const Attachment& attachment) {
    const auto* const mesh = std::get_if<Mesh>(&attachment.shape);
    return mesh == nullptr ? nullptr : mesh->geometry.get();
}

/**
 * The attachment a numbered edge is of, as an index into the setup's, and its number there.
 **/
std::optional<std::pair<std::size_t, std::size_t>> placeOf(const Setup& setup, v3d::brep::Index part) {
    std::size_t rest = part;
    for (std::size_t each = 0; each < setup.attachments.size(); each++) {
        const std::size_t count = edgeCount(setup.attachments[each]);
        if (rest < count) {
            return std::pair{ each, rest };
        }
        rest -= count;
    }
    return std::nullopt;
}

};  // namespace

/**
 **/
std::size_t edgeCount(const Attachment& attachment) {
    const v3d::brep::BRep* const geometry = meshOf(attachment);
    return geometry == nullptr ? 0 : geometry->fullEdgeCount();
}

/**
 **/
v3d::brep::Index firstEdge(const Setup& setup, std::size_t attachment) {
    std::size_t first = 0;
    for (std::size_t each = 0; each < attachment; each++) {
        first += edgeCount(setup.attachments[each]);
    }
    return static_cast<v3d::brep::Index>(first);
}

/**
 **/
std::vector<Ends> endsOf(const v3d::brep::BRep& geometry) {
    std::vector<Ends> ends(geometry.fullEdgeCount(), Ends{});
    for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(geometry, face);
        if (loop.empty()) {
            continue;
        }
        v3d::brep::Index from = geometry.edge(loop.back())->vertex();
        for (const v3d::brep::Index half : loop) {
            const v3d::brep::Index to = geometry.edge(half)->vertex();
            ends[geometry.edge(half)->fullEdge()] = { std::min(from, to), std::max(from, to) };
            from = to;
        }
    }
    return ends;
}

/**
 **/
bool hasEdge(const Setup& setup, v3d::brep::Index part) {
    return placeOf(setup, part).has_value();
}

/**
 **/
std::vector<Edge> edgesAt(const Setup& setup, const std::vector<v3d::brep::Index>& parts) {
    std::map<std::size_t, std::vector<Ends>> known;
    std::vector<Edge> edges;
    for (const v3d::brep::Index part : parts) {
        const std::optional<std::pair<std::size_t, std::size_t>> place = placeOf(setup, part);
        if (!place) {
            continue;
        }
        const auto [attachment, edge] = *place;
        const auto [found, added] = known.try_emplace(attachment);
        if (added) {
            found->second = endsOf(*meshOf(setup.attachments[attachment]));
        }
        edges.push_back({ .attachment = attachment, .ends = found->second[edge] });
    }
    return edges;
}

/**
 **/
std::vector<v3d::brep::Index> carried(const Setup& was, const Setup& now, const std::vector<v3d::brep::Index>& parts) {
    std::map<std::size_t, std::vector<Ends>> wanted;
    for (const Edge& edge : edgesAt(was, parts)) {
        wanted[edge.attachment].push_back(edge.ends);
    }
    std::vector<v3d::brep::Index> found;
    for (const auto& [attachment, edges] : wanted) {
        const auto held = std::ranges::find(now.attachments, was.attachments[attachment].id, &Attachment::id);
        if (held == now.attachments.end() || meshOf(*held) == nullptr) {
            continue;
        }
        const v3d::brep::Index first = firstEdge(now, static_cast<std::size_t>(held - now.attachments.begin()));
        const std::vector<Ends> there = endsOf(*meshOf(*held));
        for (std::size_t each = 0; each < there.size(); each++) {
            if (std::ranges::find(edges, there[each]) != edges.end()) {
                found.push_back(first + static_cast<v3d::brep::Index>(each));
            }
        }
    }
    std::ranges::sort(found);
    return found;
}

};  // namespace v3d::editor::scene::item::flat::outline
