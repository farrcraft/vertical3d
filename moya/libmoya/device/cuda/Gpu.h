/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/Gpu.h>

#include <expected>

namespace v3d::moya::device::cuda {

/**
 * An NVIDIA GPU, as the CUDA library gives it to libmoya: the GPU layer's table, and the builds of
 * OptiX's acceleration structures.
 **/
class Gpu : public gpu::Gpu {
 public:
    /**
     * Builds OptiX's acceleration structures of a scene, keeping or refitting what the input says
     * of the structures built before it. The caller owns them, and deletes them before the GPU.
     * The points of the input's meshes are read only while the structures are built.
     *
     * @param earlier the structures the input's kept and updated indices name, built on this GPU,
     *                or null when the input keeps nothing. A mesh refit in place changes them, so
     *                they are not traced again once these are built.
     **/
    [[nodiscard]] virtual std::expected<Structures *, v3d::type::Failure> build(const StructuresInput & input, Structures * earlier) = 0;
};

};  // namespace v3d::moya::device::cuda
