/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * The version of the CUDA library's table: gpu::Module, whose start gives a cuda::Gpu. A library of
 * another version is refused.
 **/
inline constexpr std::uint32_t kModuleVersion = 2;

/** The name of the function the CUDA library exports, which gives its table. **/
inline constexpr const char * kModuleEntry = "moya_cuda_module";

};  // namespace v3d::moya::device::cuda
