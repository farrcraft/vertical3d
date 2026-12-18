/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/Gpu.h>

#include <expected>

namespace v3d::moya::device::cuda {

/**
 * An NVIDIA GPU, as the CUDA library gives it to libmoya: the GPU layer's table, the builds of
 * OptiX's acceleration structures, and the callables its pipelines link.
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

    /**
     * Gives every pipeline of the code loaded onto the GPU the callables of an input, in place of
     * those it held. A pipeline made before is linked again the next time it launches. A module
     * of the same text as one the GPU holds is not compiled again. An empty input takes the
     * callables away.
     *
     * @return nothing, or why OptiX did not compile a module or find a callable, which leaves the
     *         callables as they were
     **/
    [[nodiscard]] virtual std::expected<void, v3d::type::Failure> callables(const CallablesInput & input) = 0;
};

};  // namespace v3d::moya::device::cuda
