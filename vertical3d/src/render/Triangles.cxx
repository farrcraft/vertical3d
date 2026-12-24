/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Triangles.h"
#include "Varying.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Slots.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Influence.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::render {

namespace {

namespace brep = v3d::brep;

/**
 * Whether every face of a mesh is lit by its own normal: none holds a custom normal, and every
 * face is flat, as a mesh with no flat attribute is.
 **/
bool faceted(const brep::BRep& mesh) {
    if (mesh.attributes().find(brep::Attributes::CUSTOM_NORMAL) != nullptr) {
        return false;
    }
    const std::vector<bool>* flat = mesh.attributes().values<bool>(brep::Attributes::FLAT);
    return flat == nullptr || std::ranges::all_of(*flat, [](bool each) { return each; });
}

/**
 * Values given for each corner of each triangle, as one for each point when every corner at a
 * point agrees.
 *
 * @param values one for each entry of the indices
 **/
template <typename T>
Varying<T> spread(std::vector<T> values, const std::vector<std::int32_t>& indices, std::size_t points) {
    std::vector<std::optional<T>> atPoint(points);
    for (std::size_t at = 0; at < indices.size(); at++) {
        std::optional<T>& held = atPoint[static_cast<std::size_t>(indices[at])];
        if (held && *held != values[at]) {
            return Varying<T>{ .values = std::move(values), .corners = true };
        }
        held = values[at];
    }
    Varying<T> made;
    made.values.reserve(points);
    for (const std::optional<T>& held : atPoint) {
        made.values.push_back(held.value_or(T(0.0F)));
    }
    return made;
}

/**
 * The values of a layer on corners for each corner of each triangle.
 **/
template <typename T>
std::vector<T> atCorners(const std::vector<T>& values, const std::vector<brep::Index>& corners) {
    std::vector<T> made;
    made.reserve(corners.size());
    for (const brep::Index corner : corners) {
        made.push_back(values[corner]);
    }
    return made;
}

/** A colour without its alpha. **/
std::vector<glm::vec3> opaque(const std::vector<glm::vec4>& colours) {
    std::vector<glm::vec3> made;
    made.reserve(colours.size());
    for (const glm::vec4& colour : colours) {
        made.emplace_back(colour);
    }
    return made;
}

/** Vectors, or numbers, as their floats, one after another. **/
template <typename T>
std::vector<float> flattened(const std::vector<T>& values) {
    std::vector<float> floats;
    for (const T& value : values) {
        if constexpr (std::is_same_v<T, float>) {
            floats.push_back(value);
        } else {
            for (typename T::length_type at = 0; at < T::length(); at++) {
                floats.push_back(value[at]);
            }
        }
    }
    return floats;
}

/**
 * A layer's values as one of a mesh's named attributes.
 *
 * @param parts the face or the half edge each index's triangle takes a value from, or null for a
 *        layer on points
 * @param indices the point of each corner of each triangle
 * @param points how many points the mesh has
 **/
template <typename T>
Triangles::Named namedOf(const brep::Layer& layer, const std::vector<T>& values, const std::vector<brep::Index>* parts, const std::vector<std::int32_t>& indices,
    std::size_t points) {
    Varying<T> varying;
    if (parts == nullptr) {
        varying.values = values;
    } else {
        varying = spread(atCorners(values, *parts), indices, points);
    }
    std::uint32_t width = 1;
    if constexpr (!std::is_same_v<T, float>) {
        width = static_cast<std::uint32_t>(T::length());
    }
    return { .name = layer.name,
        .colour = layer.type == brep::Type::Color,
        .width = width,
        .floats = flattened(varying.values),
        .corners = varying.corners };
}

/**
 * A layer as one of a mesh's named attributes, with namedOf()'s parameters. Weights are given no
 * value.
 **/
Triangles::Named layerOf(const brep::Layer& layer, const std::vector<brep::Index>* parts, const std::vector<std::int32_t>& indices, std::size_t points) {
    return std::visit([&layer, parts, &indices, points](const auto& values) {
        using Value = std::decay_t<decltype(values)>::value_type;
        if constexpr (std::is_same_v<Value, brep::weight::Influences>) {
            return Triangles::Named{ .name = layer.name, .floats = {} };
        } else if constexpr (std::is_same_v<Value, bool> || std::is_same_v<Value, std::int32_t>) {
            std::vector<float> floats;
            floats.reserve(values.size());
            for (const Value value : values) {
                floats.push_back(static_cast<float>(value));
            }
            return namedOf(layer, floats, parts, indices, points);
        } else if constexpr (std::is_same_v<Value, glm::vec4>) {
            return layer.type == brep::Type::Color ? namedOf(layer, opaque(values), parts, indices, points) : namedOf(layer, values, parts, indices, points);
        } else {
            return namedOf(layer, values, parts, indices, points);
        }
    }, layer.values);
}

/**
 * Cut each face of a mesh into triangles, which gives their indices and their slots. Each winds
 * counter-clockwise seen from outside, the side a renderer takes as a triangle's front.
 *
 * @param corners given the half edge each index stands for, which is the corner its values are
 *        held on
 * @param faces given the face each index's triangle is cut from
 **/
void cut(const brep::BRep& mesh, Triangles* made, std::vector<brep::Index>* corners, std::vector<brep::Index>* faces) {
    for (brep::Index face = 0; face < mesh.faceCount(); face++) {
        const std::vector<brep::Index> loop = brep::faceLoop(mesh, face);
        const std::vector<std::array<brep::Index, 3>> triangles = brep::triangulateFace(mesh, face);
        for (const std::array<brep::Index, 3>& triangle : triangles) {
            for (const brep::Index vertex : triangle) {
                made->indices.push_back(static_cast<std::int32_t>(vertex));
                faces->push_back(face);
                corners->push_back(*std::ranges::find_if(loop, [&mesh, vertex](brep::Index edge) { return mesh.edge(edge)->vertex() == vertex; }));
            }
        }
        if (!mesh.slots().empty()) {
            const std::optional<brep::Index> slot = brep::slotOf(mesh, face);
            made->slots.insert(made->slots.end(), triangles.size(), slot ? static_cast<std::int32_t>(*slot) : Triangles::NO_SLOT);
        }
    }
}

/** A mesh's first colour on corners or points, or nothing, with namedOf()'s indices and points. **/
std::optional<Varying<glm::vec3>> coloursOf(const brep::BRep& mesh, const std::vector<brep::Index>& corners, const std::vector<std::int32_t>& indices,
    std::size_t points) {
    const std::vector<brep::Layer>& layers = mesh.attributes().layers();
    const auto colours = std::ranges::find_if(layers, [](const brep::Layer& layer) {
        return layer.type == brep::Type::Color && (layer.domain == brep::Domain::Corner || layer.domain == brep::Domain::Point);
    });
    if (colours == layers.end()) {
        return std::nullopt;
    }
    const std::vector<glm::vec3> values = opaque(std::get<std::vector<glm::vec4>>(colours->values));
    if (colours->domain == brep::Domain::Point) {
        return Varying<glm::vec3>{ .values = values };
    }
    return spread(atCorners(values, corners), indices, points);
}

};  // namespace

Triangles Triangles::of(const brep::BRep& mesh, const std::set<std::string>& names) {
    Triangles made;
    std::vector<brep::Index> corners;
    std::vector<brep::Index> faces;
    cut(mesh, &made, &corners, &faces);
    made.points.reserve(mesh.vertexCount());
    for (brep::Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        made.points.push_back(mesh.vertex(vertex)->point());
    }

    if (!faceted(mesh)) {
        made.normals = spread(atCorners(brep::cornerNormals(mesh), corners), made.indices, made.points.size());
    }
    if (const brep::Layer* uvs = mesh.attributes().first(brep::Domain::Corner, brep::Type::Uv)) {
        made.uvs = spread(atCorners(std::get<std::vector<glm::vec2>>(uvs->values), corners), made.indices, made.points.size());
    }
    made.colors = coloursOf(mesh, corners, made.indices, made.points.size());
    // what each index takes a layer's value from. An edge's values are not on any corner
    const std::map<brep::Domain, const std::vector<brep::Index>*> parts{ { brep::Domain::Point, nullptr }, { brep::Domain::Face, &faces },
        { brep::Domain::Corner, &corners } };
    for (const brep::Layer& layer : mesh.attributes().layers()) {
        const auto part = parts.find(layer.domain);
        // a point's weights are a list, which a shader cannot read
        if (part != parts.end() && layer.type != brep::Type::Weights && names.contains(layer.name)) {
            made.named.push_back(layerOf(layer, part->second, made.indices, made.points.size()));
        }
    }
    return made;
}

};  // namespace v3d::editor::render
