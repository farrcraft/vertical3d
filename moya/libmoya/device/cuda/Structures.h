/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * OptiX's acceleration structures of a scene, built on a GPU, which only the CUDA library looks
 * inside. Structures built after them may keep some of their geometries and scenes, or refit a
 * mesh in place. Deleting them gives back the memory no later structures kept, and all structures
 * are deleted before the GPU that built them.
 **/
class Structures {
 public:
    Structures() = default;
    Structures(const Structures &) = delete;
    Structures & operator=(const Structures &) = delete;
    Structures(Structures &&) = delete;
    Structures & operator=(Structures &&) = delete;
    virtual ~Structures() = default;

    /** The traversable a ray starts from, as kernel code passes it to OptiX, or 0 for none. **/
    virtual std::uint64_t handle() const = 0;

    /** How many geometries were built anew, neither kept nor refit. **/
    virtual std::uint32_t builtGeometries() const = 0;

    /** How many meshes were refit in place from the structures before. **/
    virtual std::uint32_t updatedGeometries() const = 0;

    /** How many scenes were built anew, not kept from the structures before. **/
    virtual std::uint32_t builtScenes() const = 0;
};

};  // namespace v3d::moya::device::cuda
