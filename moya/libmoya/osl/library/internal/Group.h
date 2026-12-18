/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/oslexec.h>

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::moya::osl::library::internal {

/**
 * A group OSL optimised and compiled, and the outputs read after it runs: each one's symbol, and
 * whether it holds integers rather than floats, with the number it holds.
 *
 * The inputs' values lie in the group's user data, one after another as Input lays them out, so
 * each input is the floats from a first. An input of integers is given them as floats, and holds
 * the whole numbers nearest them. A group of closures has its Ci flattened after its outputs, and
 * a displacement's group gives its change to P after those.
 *
 * A group a shading system for OptiX made holds its PTX instead, with the name of its direct
 * callable and the bytes of its group data.
 **/
struct Group {
    OSL::ShaderGroupRef group{};
    std::vector<const OSL::ShaderSymbol *> symbols{};
    std::vector<std::uint32_t> integers{};
    std::vector<std::uint32_t> floats{};

    /** Whether each of the inputs' floats is held as an integer. **/
    std::vector<std::uint8_t> integerInputs{};

    /** Whether the group's closures are read after its outputs. **/
    bool closures{ false };

    /** Whether the group's change to P is read after its outputs and its closures. **/
    bool displaces{ false };

    /** The group's PTX, empty for a group compiled for the CPU. **/
    std::string ptx{};

    /** The name of the group's direct callable in its PTX. **/
    std::string entry{};

    /** The bytes of the group's group data. **/
    std::uint32_t groupdata{ 0 };
};

};  // namespace v3d::moya::osl::library::internal
