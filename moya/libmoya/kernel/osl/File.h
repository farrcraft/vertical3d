/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::kernel::osl {

/** A file a shader's texture() reads: the hash of its name, and its image in the catalog. **/
struct File {
    std::uint64_t name { 0 };
    std::uint32_t image { 0 };
};

};  // namespace v3d::moya::kernel::osl
