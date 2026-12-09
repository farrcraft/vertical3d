/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/oslexec.h>

#include <cstdint>
#include <vector>

namespace v3d::moya::osl::library::internal {

/**
 * A group OSL optimised and compiled, and the outputs read after it runs: each one's symbol, and
 * whether it holds integers rather than floats, with the number it holds.
 **/
struct Group {
    OSL::ShaderGroupRef group{};
    std::vector<const OSL::ShaderSymbol *> symbols{};
    std::vector<std::uint32_t> integers{};
    std::vector<std::uint32_t> floats{};
};

};  // namespace v3d::moya::osl::library::internal
