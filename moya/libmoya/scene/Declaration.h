/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::scene {

/**
 * How a primvar's elements spread over a geometry. RI and USD name the same five classes. A
 * constant primvar has one element for the whole geometry, and a uniform one has one per face.
 * A varying one has one per vertex, interpolated linearly, and a vertex one has one per vertex,
 * interpolated by the surface's basis. A face-varying one has one per corner of each face.
 **/
enum class Interpolation : std::uint8_t {
    Constant,
    Uniform,
    Varying,
    Vertex,
    FaceVarying
};

/** The name a description and an error message give an interpolation class. **/
const char * name(Interpolation interpolation);

/**
 * One parameter of a kind: its name, its type, how many elements it holds, whether it holds
 * samples over the shutter, and the value it has until a client sets it.
 **/
struct Declaration {
    std::string name;
    Type type { Type::Float };

    /**
     * How many elements its value holds: one for a parameter that is not an array, a count for an
     * array of that many, or kAny for an array of any length.
     **/
    std::uint32_t count { 1 };

    /**
     * The floats each element of a float primvar holds, one to four, as RI's float[n] gives it.
     * Every other declaration's elements are of one. A count counts elements, so a value holds
     * count times width floats.
     **/
    std::uint32_t width { 1 };

    /** Whether it may hold several samples, each at a time of its own. **/
    bool motion { false };

    /**
     * Its value until a client sets one. It has the declared type, and holds as many elements as
     * the count says. An array of any length may have an empty fallback.
     **/
    Value fallback;

    /** The strings a string parameter may hold. Empty for any string. **/
    std::vector<std::string> choices;

    /** The kinds of object a handle parameter may name. Empty for any other type. **/
    std::vector<std::string> targets;

    /**
     * Whether an array of handles may hold the null handle, which names nothing at its place. A
     * handle parameter that is not an array always may.
     **/
    bool gaps { false };

    /** A primvar's interpolation class. An ordinary parameter is constant. **/
    Interpolation interpolation { Interpolation::Constant };

    /** The count of an array of any length. **/
    static constexpr std::uint32_t kAny = 0;

    /** The most floats an element may hold. **/
    static constexpr std::uint32_t kMostWidth = 4;

    /**
     * Whether a value fits the declaration: its size and, for a string, its choices. A
     * declaration whose width is not one for a type other than a float, or is more than four,
     * fits no value.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> admits(const Value & value) const;
};

};  // namespace v3d::moya::scene
