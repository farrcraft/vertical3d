/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Assign.h"

#include <api/brep/internal/Fans.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "Attributes.h"
#include "BRep.h"
#include "HalfEdge.h"
#include "Index.h"
#include "Layer.h"
#include "Topology.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep {

namespace {

/**
 * @return why a part is not one of count, or nothing when every part is
 **/
std::expected<void, v3d::type::Failure> inRange(const std::vector<Index>& parts, std::size_t count, const char* kind) {
    for (const Index part : parts) {
        if (part >= count) {
            return v3d::type::fail("the mesh has no " + std::string(kind) + " " + std::to_string(part));
        }
    }
    return {};
}

/**
 * Set one attribute's value on some parts. The attribute is made, with every part at fill, when
 * the mesh has none and a part is set to something else.
 *
 * @param count how many parts the domain has, which every part is below
 **/
template <typename T>
Assigned assign(BRep& mesh, std::string_view name, Domain domain, Type type, std::size_t count, const std::vector<Index>& parts,
    const T& value, const T& fill) {
    Attributes& attributes = mesh.attributes();
    const Layer* layer = attributes.find(name);
    if (layer != nullptr && (layer->domain != domain || layer->type != type)) {
        return v3d::type::fail("the mesh's " + std::string(name) + " attribute is of another domain or type");
    }
    if (layer == nullptr) {
        if (parts.empty() || value == fill) {
            return false;
        }
        const std::expected<Layer*, v3d::type::Failure> made = attributes.add(name, domain, type, count);
        if (!made) {
            return std::unexpected(made.error());
        }
        (*made)->values = std::vector<T>(count, fill);
    }
    std::vector<T>& values = *attributes.values<T>(name);
    bool changed = false;
    for (const Index part : parts) {
        if (values[part] != value) {
            values[part] = value;
            changed = true;
        }
    }
    if (changed) {
        mesh.touch();
    }
    return changed;
}

/**
 * @return the corners of some faces, each half edge of each face's loop
 **/
std::vector<Index> cornersOf(const BRep& mesh, const std::vector<Index>& faces) {
    std::vector<Index> corners;
    for (const Index face : faces) {
        const std::vector<Index> loop = faceLoop(mesh, face);
        corners.insert(corners.end(), loop.begin(), loop.end());
    }
    return corners;
}

/**
 * @return the corners at some vertices: every half edge that ends at one
 **/
std::vector<Index> cornersAt(const BRep& mesh, const std::vector<Index>& vertices) {
    std::vector<Index> corners;
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        if (std::find(vertices.begin(), vertices.end(), mesh.edge(edge)->vertex()) != vertices.end()) {
            corners.push_back(edge);
        }
    }
    return corners;
}

/**
 * @return whether the mesh has an attribute of a name that is not of a domain and type
 **/
bool misfits(const BRep& mesh, std::string_view name, Domain domain, Type type) {
    const Layer* layer = mesh.attributes().find(name);
    return layer != nullptr && (layer->domain != domain || layer->type != type);
}

/**
 * @return a normal at unit length, or zero for one that is zero or not finite
 **/
glm::vec3 direction(const glm::vec3& normal) {
    const float length = glm::length(normal);
    return std::isfinite(length) && length > 0.0F ? normal / length : glm::vec3(0.0F);
}

/**
 * @return whether two normals are the same, which a zero normal is with any
 **/
bool same(const glm::vec3& one, const glm::vec3& other) {
    return one == glm::vec3(0.0F) || other == glm::vec3(0.0F) || glm::dot(one, other) >= SAME_NORMAL;
}

};  // namespace

/**
 **/
Assigned setSharp(BRep& mesh, const std::vector<Index>& edges, bool sharp) {
    return inRange(edges, mesh.fullEdgeCount(), "edge").and_then([&]() {
        return assign<bool>(mesh, Attributes::SHARP, Domain::Edge, Type::Bool, mesh.fullEdgeCount(), edges, sharp, false);
    });
}

/**
 **/
Assigned setFlat(BRep& mesh, const std::vector<Index>& faces, bool flat) {
    return inRange(faces, mesh.faceCount(), "face").and_then([&]() {
        return assign<bool>(mesh, Attributes::FLAT, Domain::Face, Type::Bool, mesh.faceCount(), faces, flat, true);
    });
}

/**
 **/
Assigned setNormals(BRep& mesh, const std::vector<glm::vec3>& normals) {
    if (normals.size() != mesh.edgeCount()) {
        return v3d::type::fail("there are " + std::to_string(normals.size()) + " normals for the mesh's " + std::to_string(mesh.edgeCount()) +
            " corners");
    }
    if (misfits(mesh, Attributes::FLAT, Domain::Face, Type::Bool) || misfits(mesh, Attributes::SHARP, Domain::Edge, Type::Bool) ||
        misfits(mesh, Attributes::CUSTOM_NORMAL, Domain::Corner, Type::Float2)) {
        return v3d::type::fail("the mesh's flat, sharp or custom_normal attribute is of another domain or type");
    }
    const Attributes was = mesh.attributes();
    std::vector<glm::vec3> wanted;
    wanted.reserve(normals.size());
    for (const glm::vec3& normal : normals) {
        wanted.push_back(direction(normal));
    }

    // a face is flat where every corner has its own normal
    std::vector<bool> smooth(mesh.faceCount(), false);
    std::vector<Index> flatFaces;
    std::vector<Index> smoothFaces;
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const glm::vec3 own = internal::faceNormal(mesh, face);
        const std::vector<Index> loop = faceLoop(mesh, face);
        smooth[face] = !std::all_of(loop.begin(), loop.end(), [&](Index corner) { return same(wanted[corner], own); });
        (smooth[face] ? smoothFaces : flatFaces).push_back(face);
    }

    // an edge between smooth faces is sharp where their normals part at either end
    std::vector<Index> before(mesh.edgeCount(), INVALID_ID);
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const Index next = mesh.edge(edge)->next();
        if (next < before.size()) {
            before[next] = edge;
        }
    }
    std::vector<bool> parts(mesh.fullEdgeCount(), false);
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const HalfEdge* half = mesh.edge(edge);
        const Index other = half->pair();
        if (other == INVALID_ID || other < edge || half->face() == INVALID_ID || mesh.edge(other)->face() == INVALID_ID ||
            !smooth[half->face()] || !smooth[mesh.edge(other)->face()] || before[edge] == INVALID_ID || before[other] == INVALID_ID) {
            continue;
        }
        // this side's corners at the edge's end and start, against the other side's
        parts[half->fullEdge()] = !same(wanted[edge], wanted[before[other]]) || !same(wanted[before[edge]], wanted[other]);
    }
    std::vector<Index> sharpEdges;
    std::vector<Index> softEdges;
    for (Index edge = 0; edge < parts.size(); edge++) {
        (parts[edge] ? sharpEdges : softEdges).push_back(edge);
    }
    // every part is in range and every attribute of the right kind, so none of these refuses
    std::ignore = setFlat(mesh, smoothFaces, false);
    std::ignore = setFlat(mesh, flatFaces, true);
    std::ignore = setSharp(mesh, sharpEdges, true);
    std::ignore = setSharp(mesh, softEdges, false);

    // what the flags do not derive is kept on the corner
    const internal::Fans fans(mesh);
    std::vector<glm::vec2> held(mesh.edgeCount(), glm::vec2(0.0F));
    bool custom = false;
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        if (!same(wanted[corner], fans.derived(corner))) {
            held[corner] = fans.encode(corner, wanted[corner]);
            custom = custom || held[corner] != glm::vec2(0.0F);
        }
    }
    Attributes& attributes = mesh.attributes();
    if (custom) {
        attributes.add(Attributes::CUSTOM_NORMAL, Domain::Corner, Type::Float2, mesh.edgeCount()).value()->values = held;
    } else {
        attributes.remove(Attributes::CUSTOM_NORMAL);
    }
    const bool changed = attributes != was;
    if (changed) {
        mesh.touch();
    }
    return changed;
}

/**
 **/
Assigned setCrease(BRep& mesh, Domain domain, const std::vector<Index>& parts, float sharpness) {
    if (domain != Domain::Edge && domain != Domain::Point) {
        return v3d::type::fail("a crease is on edges or points");
    }
    if (!std::isfinite(sharpness)) {
        return v3d::type::fail("a crease's sharpness is a number from 0 to " + std::to_string(static_cast<int>(GREATEST_CREASE)));
    }
    const float clamped = std::clamp(sharpness, 0.0F, GREATEST_CREASE);
    const bool edges = domain == Domain::Edge;
    const std::size_t count = edges ? mesh.fullEdgeCount() : mesh.vertexCount();
    return inRange(parts, count, edges ? "edge" : "vertex").and_then([&]() {
        return assign<float>(mesh, edges ? Attributes::EDGE_CREASE : Attributes::POINT_CREASE, domain, Type::Float, count, parts, clamped, 0.0F);
    });
}

/**
 **/
Assigned setColor(BRep& mesh, Domain domain, const std::vector<Index>& parts, const glm::vec4& colour) {
    if (domain != Domain::Point && domain != Domain::Face) {
        return v3d::type::fail("a colour is painted on points or faces");
    }
    for (int channel = 0; channel < 4; channel++) {
        if (!std::isfinite(colour[channel]) || colour[channel] < 0.0F) {
            return v3d::type::fail("each part of a colour is a number of 0 or more");
        }
    }
    const bool points = domain == Domain::Point;
    if (const std::expected<void, v3d::type::Failure> found = inRange(parts, points ? mesh.vertexCount() : mesh.faceCount(), points ? "vertex" : "face");
        !found) {
        return std::unexpected(found.error());
    }

    Layer* layer = mesh.attributes().find(Attributes::COLOR);
    if (layer != nullptr && (layer->type != Type::Color || (layer->domain != Domain::Point && layer->domain != Domain::Corner))) {
        return v3d::type::fail("the mesh's color attribute is not a colour on points or corners");
    }
    // with no colour, the one made is on the domain painted, so painting points keeps one value
    // for each point
    const bool onPoints = layer == nullptr ? points : layer->domain == Domain::Point;
    if (points && onPoints) {
        return assign<glm::vec4>(mesh, Attributes::COLOR, Domain::Point, Type::Color, mesh.vertexCount(), parts, colour, UNPAINTED);
    }
    const std::vector<Index> corners = points ? cornersAt(mesh, parts) : cornersOf(mesh, parts);
    if (layer != nullptr && onPoints) {
        // a face painted the colour its points have already changes nothing, so the colour
        // stays on points
        const std::vector<glm::vec4>& held = *mesh.attributes().values<glm::vec4>(Attributes::COLOR);
        const bool same = std::all_of(corners.begin(), corners.end(),
            [&](Index corner) { return held[mesh.edge(corner)->vertex()] == colour; });
        if (same) {
            return false;
        }
        std::vector<glm::vec4> moved(mesh.edgeCount());
        for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
            moved[corner] = held[mesh.edge(corner)->vertex()];
        }
        layer->domain = Domain::Corner;
        layer->values = moved;
        mesh.touch();
        std::ignore = assign<glm::vec4>(mesh, Attributes::COLOR, Domain::Corner, Type::Color, mesh.edgeCount(), corners, colour, UNPAINTED);
        return true;
    }
    return assign<glm::vec4>(mesh, Attributes::COLOR, Domain::Corner, Type::Color, mesh.edgeCount(), corners, colour, UNPAINTED);
}

/**
 **/
Assigned setSlot(BRep& mesh, const std::vector<Index>& faces, const std::optional<Index>& slot) {
    if (slot && *slot >= mesh.slots().size()) {
        return v3d::type::fail("the mesh has no material slot " + std::to_string(*slot));
    }
    if (auto held = inRange(faces, mesh.faceCount(), "face"); !held) {
        return std::unexpected(held.error());
    }
    const std::int32_t number = slot ? static_cast<std::int32_t>(*slot) : NO_SLOT;
    return assign(mesh, Attributes::MATERIAL, Domain::Face, Type::Int, mesh.faceCount(), faces, number, NO_SLOT);
}

/**
 **/
float creaseOf(const BRep& mesh, Domain domain, const std::vector<Index>& parts) {
    if (parts.empty() || (domain != Domain::Edge && domain != Domain::Point)) {
        return 0.0F;
    }
    const bool edges = domain == Domain::Edge;
    const Layer* layer = mesh.attributes().find(edges ? Attributes::EDGE_CREASE : Attributes::POINT_CREASE);
    const std::size_t count = edges ? mesh.fullEdgeCount() : mesh.vertexCount();
    if (layer == nullptr || layer->domain != domain || layer->type != Type::Float || !inRange(parts, count, "part")) {
        return 0.0F;
    }
    const std::vector<float>& values = std::get<std::vector<float>>(layer->values);
    float sum = 0.0F;
    for (const Index part : parts) {
        sum += values[part];
    }
    return sum / static_cast<float>(parts.size());
}

/**
 **/
glm::vec4 colorOf(const BRep& mesh, Domain domain, const std::vector<Index>& parts) {
    if (parts.empty() || (domain != Domain::Point && domain != Domain::Face)) {
        return UNPAINTED;
    }
    const bool points = domain == Domain::Point;
    const Layer* layer = mesh.attributes().find(Attributes::COLOR);
    if (layer == nullptr || layer->type != Type::Color || (layer->domain != Domain::Point && layer->domain != Domain::Corner) ||
        !inRange(parts, points ? mesh.vertexCount() : mesh.faceCount(), "part")) {
        return UNPAINTED;
    }
    const std::vector<glm::vec4>& values = std::get<std::vector<glm::vec4>>(layer->values);
    std::vector<glm::vec4> found;
    if (points && layer->domain == Domain::Point) {
        for (const Index part : parts) {
            found.push_back(values[part]);
        }
    } else {
        // a colour on points is read at each corner's point, and one on corners at the corner
        const bool onPoints = layer->domain == Domain::Point;
        for (const Index corner : points ? cornersAt(mesh, parts) : cornersOf(mesh, parts)) {
            found.push_back(values[onPoints ? mesh.edge(corner)->vertex() : corner]);
        }
    }
    if (found.empty()) {
        return UNPAINTED;
    }
    glm::vec4 sum(0.0F);
    for (const glm::vec4& each : found) {
        sum += each;
    }
    return sum / static_cast<float>(found.size());
}

};  // namespace v3d::brep
