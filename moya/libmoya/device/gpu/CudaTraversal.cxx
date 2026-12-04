/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/CudaTraversal.h>

#include <moya/libmoya/kernel/geometry/BruteForce.h>

namespace v3d::moya::device::gpu {

CudaTraversal::CudaTraversal(const kernel::geometry::BruteForce & bruteForce) : bruteForce_(bruteForce) {
}

const kernel::geometry::BruteForce & CudaTraversal::bruteForce() const {
    return bruteForce_;
}

};  // namespace v3d::moya::device::gpu
