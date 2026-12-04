/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/gpu/Gpu.h>

#include <cstdint>
#include <expected>

namespace v3d::moya::device::gpu {

/**
 * A GPU back end's table, which its library exports one function to give. libmoya and the library
 * are built by the same compiler against the same runtime, so a Gpu made by the library is used
 * and deleted by libmoya. Each back end names its own version of the table, and libmoya refuses a
 * library of another.
 **/
struct Module {
    using Start = std::expected<Gpu *, v3d::type::Failure> (*)(std::uint32_t index);

    std::uint32_t version { 0 };

    /**
     * Starts the vendor's runtime on the GPU of the given index among the runtime's GPUs, and
     * loads the device's kernels from beside the library. The caller owns the GPU it gives, and
     * deletes it before unloading the library.
     *
     * @return the GPU, or why there is none: the runtime does not load or has no GPU of the index,
     *         or the GPU runs none of the device's code
     **/
    Start start { nullptr };
};

/** The type of the function a back end's library exports. **/
using ModuleEntry = const Module * (*)();

};  // namespace v3d::moya::device::gpu
