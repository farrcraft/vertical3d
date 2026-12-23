/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/gpu/Gpu.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>

#include <expected>
#include <string>

namespace v3d::moya::device::hip {

/**
 * An AMD GPU, as the HIP library gives it to libmoya: the GPU layer's table, and the builds of HIP
 * RT's hierarchies.
 **/
class Gpu : public gpu::Gpu {
 public:
    /**
     * Why OIDN's HIP device cannot denoise in this GPU's memory, or empty when it can. OIDN's
     * device loads HIP 7 alone, and a GPU may render on the driver's HIP 6. OIDN's device is then
     * not asked for, since it would load a second runtime beside the GPU's.
     **/
    virtual std::string undenoised() const = 0;

    /**
     * Builds HIP RT's hierarchies of a scene, keeping what the input says of the hierarchies built
     * before it. The caller owns them, and deletes them before the GPU. The points of the input's
     * meshes are read only while the hierarchies are built.
     *
     * @param earlier the hierarchies the input's kept indices name, built on this GPU, or null
     *                when the input keeps nothing
     **/
    [[nodiscard]] virtual std::expected<Hierarchies *, v3d::type::Failure> build(const HierarchiesInput & input, const Hierarchies * earlier) = 0;
};

};  // namespace v3d::moya::device::hip
