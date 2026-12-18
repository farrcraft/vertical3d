/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * One parameter of a compiled shader, as OSL's query reads it. Each pointer lives until the call
 * that gives the parameter returns.
 **/
struct Parameter {
    const char * name { nullptr };

    /**
     * The type of one element, as OSL names it: `float`, `int`, `string`, `color`, `point`,
     * `vector`, `normal` or `matrix`. A closure's is `closure color`, and a structure's is
     * `struct` and the structure's name.
     **/
    const char * type { nullptr };

    /**
     * How many elements it holds: 0 when it is not an array, and kAnyLength for an array of any
     * length.
     **/
    std::int32_t length { 0 };

    /** 1 for an output, 0 for an input. **/
    std::uint32_t output { 0 };

    /** 1 when the shader gives it a default. **/
    std::uint32_t defaulted { 0 };

    /** The default's floats, for a type of floats, element after element. **/
    const float * floats { nullptr };
    std::size_t floatCount { 0 };

    /** The default's integers, for an int. **/
    const int * ints { nullptr };
    std::size_t intCount { 0 };

    /** The default's strings, for a string. **/
    const char * const * strings { nullptr };
    std::size_t stringCount { 0 };
};

/** A Parameter's length when it is an array of any length. **/
inline constexpr std::int32_t kAnyLength = -1;

};  // namespace v3d::moya::osl::library
