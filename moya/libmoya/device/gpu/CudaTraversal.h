/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

namespace v3d::moya::device::gpu {

/** The CUDA device's traversal: the brute-force traversal of triangles placed on the GPU. **/
class CudaTraversal final : public Traversal {
 public:
    /** The brute-force traversal of placed triangles, which outlive it. **/
    explicit CudaTraversal(const kernel::geometry::BruteForce & bruteForce);

    const kernel::geometry::BruteForce & bruteForce() const;

 private:
    kernel::geometry::BruteForce bruteForce_;
};

};  // namespace v3d::moya::device::gpu
