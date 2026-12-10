/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * A group of shaders: its layers, each after every layer that feeds it, the links between them,
 * the inputs given at each point, and the outputs read after it runs. A group of a surface's
 * closures has its closures read after it runs too, and a displacement's group its change to P.
 **/
struct Description {
    /**
     * A parameter of a layer given a value that holds for every point. Each pointer lives until the
     * call that is given it returns.
     **/
    struct Value {
        const char * name { nullptr };

        /**
         * The type of one element, as OSL names it: `float`, `int`, `string`, `color`, `point`,
         * `vector`, `normal` or `matrix`.
         **/
        const char * type { nullptr };

        /** How many elements it holds: 0 when it is not an array. **/
        std::int32_t length { 0 };

        /**
         * The value, in the one of these its type holds: floats element after element, integers or
         * strings.
         **/
        const float * floats { nullptr };
        std::size_t floatCount { 0 };
        const std::int32_t * ints { nullptr };
        std::size_t intCount { 0 };
        const char * const * strings { nullptr };
        std::size_t stringCount { 0 };
    };

    /** One shader of a group, by the name the shading system loaded it as, with its values. **/
    struct Layer {
        const char * shader { nullptr };

        /** The layer's name, which no other layer of the group has. **/
        const char * name { nullptr };

        const Value * values { nullptr };
        std::size_t count { 0 };
    };

    /** An output of one layer that feeds an input of a later one, by their places in the group. **/
    struct Link {
        std::uint32_t from { 0 };
        const char * output { nullptr };
        std::uint32_t to { 0 };
        const char * input { nullptr };
    };

    /**
     * An input of a layer given a value at each point. The values of every input lie one after
     * another, in the order the inputs are named. Each takes as many floats as its type holds:
     * one for a `float` or an `int`, three for a `color`, `point`, `vector` or `normal`, and
     * sixteen for a `matrix`, row after row. An `int` is given as a float, and the group takes
     * the whole number nearest it.
     **/
    struct Input {
        std::uint32_t layer { 0 };
        const char * parameter { nullptr };

        /** The parameter's type, as OSL names it. **/
        const char * type { nullptr };
    };

    /** An output of a layer that is read after the group runs. **/
    struct Output {
        std::uint32_t layer { 0 };
        const char * parameter { nullptr };
    };

    const Layer * layers { nullptr };
    std::size_t layerCount { 0 };
    const Link * links { nullptr };
    std::size_t linkCount { 0 };
    const Input * inputs { nullptr };
    std::size_t inputCount { 0 };
    const Output * outputs { nullptr };
    std::size_t outputCount { 0 };

    /**
     * 1 when the group's closures, its Ci once it runs, are read after its outputs, flattened as
     * kernel/bsdf/Nodes.h lays them out in kernel::bsdf::kFlattenedFloats floats.
     **/
    std::uint32_t closures { 0 };

    /**
     * 1 when the group is a displacement, whose change to P once it runs is read after its
     * outputs and its closures, as three floats in world space.
     **/
    std::uint32_t displaces { 0 };
};

};  // namespace v3d::moya::osl::library
