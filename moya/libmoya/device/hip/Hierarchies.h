/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::hip {

/**
 * HIP RT's hierarchies, built on a GPU, which only the HIP library looks inside. Hierarchies built
 * after them may keep some of their geometries and scenes. Deleting them gives back the memory no
 * later hierarchies kept, and every hierarchies is deleted before the GPU that built it.
 **/
class Hierarchies {
 public:
    Hierarchies() = default;
    Hierarchies(const Hierarchies &) = delete;
    Hierarchies & operator=(const Hierarchies &) = delete;
    Hierarchies(Hierarchies &&) = delete;
    Hierarchies & operator=(Hierarchies &&) = delete;
    virtual ~Hierarchies() = default;

    /** The scene a ray starts from, as kernel code passes it to HIP RT. **/
    virtual void * scene() const = 0;

    /** The table of custom functions, as kernel code passes it to HIP RT. **/
    virtual void * functions() const = 0;

    /** How many geometries were built anew, not kept from the hierarchies before. **/
    virtual std::uint32_t builtGeometries() const = 0;

    /** How many scenes were built anew, not kept from the hierarchies before. **/
    virtual std::uint32_t builtScenes() const = 0;
};

};  // namespace v3d::moya::device::hip
