/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "BRep.h"

#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <api/type/geometry/AABBox.h>

#include "Attributes.h"
#include "Layer.h"
#include "Face.h"
#include "HalfEdge.h"
#include "Index.h"
#include "Vertex.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>

namespace v3d::brep {
const Index BRep::INVALID_ID = v3d::brep::INVALID_ID;


BRep::BRep() {
}

BRep::~BRep() {
}

HalfEdge* BRep::edge(Index index) {
    if (index < edges_.size()) {
        return &edges_[index];
    }
    return 0;
}

Face* BRep::face(Index index) {
    if (index < faces_.size()) {
        return &faces_[index];
    }
    return 0;
}

Vertex* BRep::vertex(Index vert) {
    if (vert < vertices_.size()) {
        return &vertices_[vert];
    }
    return 0;
}

const HalfEdge* BRep::edge(Index index) const {
    return index < edges_.size() ? &edges_[index] : nullptr;
}

const Face* BRep::face(Index index) const {
    return index < faces_.size() ? &faces_[index] : nullptr;
}

const Vertex* BRep::vertex(Index vert) const {
    return vert < vertices_.size() ? &vertices_[vert] : nullptr;
}

bool BRep::refers(Index reference, std::size_t count, bool optional) {
    if (reference == INVALID_ID) {
        return optional;
    }
    return reference < count;
}

std::expected<void, v3d::type::Failure> BRep::pairsMutual(const BRep& mesh) {
    std::vector<std::size_t> sides(mesh.fullEdgeCount(), 0);
    for (Index id = 0; id < mesh.edgeCount(); id++) {
        const Index pair = mesh.edge(id)->pair();
        if (pair != INVALID_ID && (pair == id || mesh.edge(pair)->pair() != id)) {
            return v3d::type::fail("edge " + std::to_string(id) + "'s pair " + std::to_string(pair) + " does not pair it back");
        }
        if (pair != INVALID_ID && mesh.edge(pair)->fullEdge() != mesh.edge(id)->fullEdge()) {
            return v3d::type::fail("edge " + std::to_string(id) + " and its pair " + std::to_string(pair) + " name different numbered edges");
        }
        sides[mesh.edge(id)->fullEdge()]++;
    }
    for (Index id = 0; id < mesh.edgeCount(); id++) {
        const std::size_t expected = mesh.edge(id)->pair() == INVALID_ID ? 1 : 2;
        if (sides[mesh.edge(id)->fullEdge()] != expected) {
            return v3d::type::fail("numbered edge " + std::to_string(mesh.edge(id)->fullEdge()) + " is named by " +
                std::to_string(sides[mesh.edge(id)->fullEdge()]) + " half edges");
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> BRep::loopSound(const BRep& mesh, Index face) {
    const std::string name = "face " + std::to_string(face);
    const Index start = mesh.face(face)->edge();
    std::vector<Index> loop;
    std::vector<bool> seen(mesh.edgeCount(), false);
    Index current = start;
    do {
        if (current == INVALID_ID || seen[current]) {
            return v3d::type::fail(name + "'s loop does not close");
        }
        seen[current] = true;
        loop.push_back(current);
        const Index named = mesh.edge(current)->face();
        if (named != face) {
            return v3d::type::fail("edge " + std::to_string(current) + " is in " + name + "'s loop and names face " +
                (named == INVALID_ID ? std::string("none") : std::to_string(named)));
        }
        current = mesh.edge(current)->next();
    } while (current != start);

    // a half edge runs from the vertex the one before it ends at to the vertex it ends at
    std::set<std::pair<Index, Index>> spans;
    for (std::size_t entry = 0; entry < loop.size(); entry++) {
        const Index from = mesh.edge(loop[(entry + loop.size() - 1) % loop.size()])->vertex();
        const Index to = mesh.edge(loop[entry])->vertex();
        if (!spans.insert(std::minmax(from, to)).second) {
            return v3d::type::fail(name + " has two edges between vertices " + std::to_string(std::min(from, to)) +
                " and " + std::to_string(std::max(from, to)));
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> BRep::validate(void) const {
    for (std::size_t id = 0; id < edges_.size(); id++) {
        const HalfEdge & edge = edges_[id];
        if (!refers(edge.vertex(), vertices_.size(), false) || !refers(edge.face(), faces_.size(), true) ||
            !refers(edge.pair(), edges_.size(), true) || !refers(edge.next(), edges_.size(), true) ||
            !refers(edge.fullEdge(), fullEdges_, false)) {
            return v3d::type::fail("edge " + std::to_string(id) + " names something the mesh does not hold");
        }
    }
    for (std::size_t id = 0; id < faces_.size(); id++) {
        if (!refers(faces_[id].edge(), edges_.size(), false)) {
            return v3d::type::fail("face " + std::to_string(id) + " names an edge the mesh does not hold");
        }
    }
    if (auto named = namesSound(slots_, "material slot"); !named) {
        return named;
    }
    if (auto named = namesSound(groups_, "weight group"); !named) {
        return named;
    }
    if (auto valid = attributes_.validate(counts()); !valid) {
        return valid;
    }
    return groupsHeld();
}

std::expected<void, v3d::type::Failure> BRep::namesSound(const std::vector<std::string>& names, const std::string& kind) {
    std::set<std::string> named;
    for (const std::string& name : names) {
        if (name.empty()) {
            return v3d::type::fail("a " + kind + " has no name");
        }
        if (!named.insert(name).second) {
            std::string reason = "two ";
            reason.append(kind).append("s are named ").append(name);
            return v3d::type::fail(reason);
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> BRep::groupsHeld(void) const {
    const std::vector<weight::Influences>* lists = attributes_.values<weight::Influences>(Attributes::WEIGHTS);
    if (lists == nullptr) {
        return {};
    }
    for (std::size_t point = 0; point < lists->size(); point++) {
        // the list is in group order, so its last group is its greatest
        const weight::Influences& list = (*lists)[point];
        if (!list.empty() && list.back().group >= groups_.size()) {
            return v3d::type::fail("vertex " + std::to_string(point) + " is in weight group " + std::to_string(list.back().group) +
                ", which the mesh does not hold");
        }
    }
    return {};
}

size_t BRep::vertexCount(void) const {
    return vertices_.size();
}

size_t BRep::edgeCount(void) const {
    return edges_.size();
}

size_t BRep::faceCount(void) const {
    return faces_.size();
}

size_t BRep::fullEdgeCount(void) const {
    return fullEdges_;
}

Attributes::Counts BRep::counts(void) const {
    Attributes::Counts counts{};
    counts[static_cast<std::size_t>(Domain::Point)] = vertices_.size();
    counts[static_cast<std::size_t>(Domain::Edge)] = fullEdges_;
    counts[static_cast<std::size_t>(Domain::Face)] = faces_.size();
    counts[static_cast<std::size_t>(Domain::Corner)] = edges_.size();
    return counts;
}

Index BRep::addVertex(const Vertex& v) {
    changes_++;
    vertices_.push_back(v);
    attributes_.grow(Domain::Point);
    return static_cast<Index>(vertices_.size() - 1);
}

Index BRep::addEdge(const HalfEdge& newEdge) {
    changes_++;
    edges_.push_back(newEdge);
    attributes_.grow(Domain::Corner);
    const Index added = static_cast<Index>(edges_.size() - 1);
    if (edges_[added].fullEdge() == INVALID_ID) {
        edges_[added].fullEdge(addFullEdge());
    }
    return added;
}

Index BRep::addFullEdge(void) {
    changes_++;
    attributes_.grow(Domain::Edge);
    return static_cast<Index>(fullEdges_++);
}

Index BRep::addFace(const Face& newFace) {
    changes_++;
    faces_.push_back(newFace);
    attributes_.grow(Domain::Face);
    return static_cast<Index>(faces_.size() - 1);
}

void BRep::numberEdges(void) {
    changes_++;
    fullEdges_ = 0;
    for (HalfEdge& edge : edges_) {
        edge.fullEdge(INVALID_ID);
    }
    for (std::size_t id = 0; id < edges_.size(); id++) {
        if (edges_[id].fullEdge() != INVALID_ID) {
            continue;
        }
        const Index number = static_cast<Index>(fullEdges_++);
        edges_[id].fullEdge(number);
        const Index pair = edges_[id].pair();
        if (pair < edges_.size() && pair != id && edges_[pair].fullEdge() == INVALID_ID) {
            edges_[pair].fullEdge(number);
        }
    }
    attributes_.reset(Domain::Edge, fullEdges_);
}

const Attributes& BRep::attributes(void) const noexcept {
    return attributes_;
}

Attributes& BRep::attributes(void) noexcept {
    return attributes_;
}

const std::vector<std::string>& BRep::slots(void) const noexcept {
    return slots_;
}

std::vector<std::string>& BRep::slots(void) noexcept {
    return slots_;
}

const std::vector<std::string>& BRep::groups(void) const noexcept {
    return groups_;
}

std::vector<std::string>& BRep::groups(void) noexcept {
    return groups_;
}

std::uint64_t BRep::changes(void) const noexcept {
    return changes_;
}

void BRep::touch(void) noexcept {
    changes_++;
}

BRep::Snapshot BRep::snapshot(void) const {
    Snapshot snapshot;
    snapshot.vertices = vertices_;
    snapshot.edges = edges_;
    snapshot.faces = faces_;
    snapshot.fullEdges = fullEdges_;
    snapshot.attributes = attributes_;
    snapshot.slots = slots_;
    snapshot.groups = groups_;
    return snapshot;
}

void BRep::restore(const Snapshot& snapshot) {
    changes_++;
    vertices_ = snapshot.vertices;
    edges_ = snapshot.edges;
    faces_ = snapshot.faces;
    fullEdges_ = snapshot.fullEdges;
    attributes_ = snapshot.attributes;
    slots_ = snapshot.slots;
    groups_ = snapshot.groups;
}

std::expected<void, v3d::type::Failure> BRep::validateStrict(void) const {
    if (auto valid = validate(); !valid) {
        return valid;
    }
    if (auto mutual = pairsMutual(*this); !mutual) {
        return mutual;
    }
    for (Index id = 0; id < faces_.size(); id++) {
        if (auto sound = loopSound(*this, id); !sound) {
            return sound;
        }
    }
    return {};
}

// calculate object-space bounds of mesh
v3d::type::geometry::AABBox BRep::bound(void) const {
    v3d::type::geometry::AABBox extents;
    if (vertices_.empty()) {
        return extents;
    }
    glm::vec3 min;
    glm::vec3 max;
    min = vertices_[0].point();
    max = min;
    glm::vec3 vt;
    for (Index index = 1; index < static_cast<Index>(vertices_.size()); index++) {
        vt = vertices_[index].point();
        min = glm::min(min, vt);
        max = glm::max(max, vt);
    }
    extents.extents(min, max);
    return extents;
}

};  // namespace v3d::brep
