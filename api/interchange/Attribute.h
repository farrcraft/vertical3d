/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::interchange {

/**
 * The part of a mesh an attribute gives one value for.
 *
 * Mesh is one value for the whole mesh. Face is one for each face, in the order of counts. Point
 * is one for each point. Corner is one for each entry of indices, which is a face's corner at a
 * point.
 **/
enum class Domain : std::uint8_t { Mesh, Face, Point, Corner };

/**
 * Values a file gives a mesh's parts, under the name the file gives them.
 **/
template <typename T>
struct Attribute {
    std::string name;
    Domain domain = Domain::Corner;
    std::vector<T> values;

    bool operator==(const Attribute& other) const = default;
};

};  // namespace v3d::interchange
