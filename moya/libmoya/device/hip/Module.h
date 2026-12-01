/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/hip/Gpu.h>

#include <cstdint>
#include <expected>

namespace v3d::moya::device::hip {

/** The version of the table below. A library of another version is refused. **/
inline constexpr std::uint32_t kModuleVersion = 1;

/** The name of the function the HIP library exports, which gives its table. **/
inline constexpr const char * kModuleEntry = "moya_hip_module";

/**
 * The HIP library's table. libmoya and the library are built by the same compiler against the same
 * runtime, so a Gpu made by the library is used and deleted by libmoya.
 **/
struct Module {
    using Start = std::expected<Gpu *, v3d::type::Failure> (*)();

    std::uint32_t version { 0 };

    /**
     * Starts HIP on the first GPU, and loads the HIP device's kernels from the code objects beside
     * the library. The caller owns the GPU it gives, and deletes it before unloading the library.
     *
     * @return the GPU, or why there is none: HIP's runtime does not load or finds no GPU, or the
     *         GPU runs none of the code objects
     **/
    Start start { nullptr };
};

/** The type of the function the HIP library exports. **/
using ModuleEntry = const Module * (*)();

};  // namespace v3d::moya::device::hip
