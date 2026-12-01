/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::moya::device::hip {

/**
 * HIP RT's hierarchies, built on a GPU, which only the HIP library looks inside. Deleting them
 * gives back their memory, before the GPU that built them is deleted.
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
};

};  // namespace v3d::moya::device::hip
