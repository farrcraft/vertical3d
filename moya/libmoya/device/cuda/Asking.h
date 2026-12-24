/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/Traversal.h>
#include <moya/libmoya/kernel/geometry/figure/Front.h>

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * What the any-hit and intersection programs read while a ray is traced. It holds the traversal,
 * the ray's own time and its time held to the shutter, and the filter. The filter's kind is the
 * index of its type among the traversal's filters. A search for the nearest hit gives a front,
 * which keeps the hits on figures' parts.
 **/
template <typename... F>
struct Asking {
    const Traversal<F...> * traversal { nullptr };
    float time { 0.0F };
    float held { 0.0F };
    void * filter { nullptr };
    std::uint32_t kind { 0 };
    kernel::geometry::figure::Front * front { nullptr };
};

};  // namespace v3d::moya::device::cuda
