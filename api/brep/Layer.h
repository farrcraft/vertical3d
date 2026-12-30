/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/Influence.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep {

/**
 * The part of a mesh an attribute holds one value for.
 *
 * Point is a vertex. Edge is a numbered edge, which both half edges of a pair name, so an edge
 * has one value whether it has one face or two. Face is a face. Corner is a half edge, standing
 * for the corner of its face at the vertex it ends at.
 **/
enum class Domain : std::uint8_t { Point, Edge, Face, Corner };

/**
 * What one value of an attribute is.
 *
 * Bool, Int and Float are one value. Float2, Float3 and Float4 are vectors of floats. Uv is a
 * texture coordinate, two floats with v running up from the bottom left. Color is a linear red,
 * green, blue and alpha, four floats. A Uv holds what a Float2 does, and a Color what a Float4
 * does. The type says what the values mean, which lets a writer and a view find them. Weights is a
 * list of the weight groups a point is in, with its weight in each, so it has no fixed size.
 **/
enum class Type : std::uint8_t { Bool, Int, Float, Float2, Float3, Float4, Uv, Color, Weights };

/**
 * The values of one attribute, one for each part of its domain. Which alternative it holds
 * follows from the attribute's type.
 **/
using Values = std::variant<std::vector<bool>, std::vector<std::int32_t>, std::vector<float>, std::vector<glm::vec2>, std::vector<glm::vec3>, std::vector<glm::vec4>,
std::vector<weight::Influences>>;

/**
 * One named attribute: its domain, its type and its values.
 **/
struct Layer {
    std::string name;
    Domain domain = Domain::Point;
    Type type = Type::Float;
    Values values;

    bool operator==(const Layer& other) const = default;

    /**
     * @return how many values the layer holds
     **/
    std::size_t size() const;
};

};  // namespace v3d::brep
