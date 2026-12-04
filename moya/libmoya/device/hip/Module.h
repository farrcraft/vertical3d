/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::hip {

/**
 * The version of the HIP library's table: gpu::Module, whose start gives a hip::Gpu. A library of
 * another version is refused.
 **/
inline constexpr std::uint32_t kModuleVersion = 3;

/** The name of the function the HIP library exports, which gives its table. **/
inline constexpr const char * kModuleEntry = "moya_hip_module";

};  // namespace v3d::moya::device::hip
