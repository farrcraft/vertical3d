/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::moya::osl {

/** One parameter of a compiled shader, as OSL's query reads it. **/
struct Parameter {
    std::string name;

    /**
     * The type of one element, as OSL names it: `float`, `int`, `string`, `color`, `point`,
     * `vector`, `normal` or `matrix`. A closure's is `closure color`, and a structure's is
     * `struct` and the structure's name.
     **/
    std::string type;

    /**
     * How many elements it holds: 0 when it is not an array, and kAnyLength for an array of any
     * length.
     **/
    std::int32_t length { 0 };

    bool output { false };

    /** Whether the shader gives it a default. **/
    bool defaulted { false };

    /**
     * The default, in the one of these its type holds: floats element after element, integers or
     * strings.
     **/
    std::vector<float> floats;
    std::vector<std::int32_t> integers;
    std::vector<std::string> strings;

    /** Its type as OSL's source writes it, such as `color`, `float[3]` or `float[]`. **/
    std::string written() const;
};

/** A Parameter's length when it is an array of any length. **/
inline constexpr std::int32_t kAnyLength = -1;

};  // namespace v3d::moya::osl
