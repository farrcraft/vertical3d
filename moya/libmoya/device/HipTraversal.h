/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

namespace v3d::moya::device {

/**
 * The HIP device's traversal of a scene: the brute-force traversal of triangles placed on the
 * GPU.
 **/
class HipTraversal final : public Traversal {
 public:
    /** The brute-force traversal of placed triangles, which outlive it. **/
    explicit HipTraversal(const kernel::geometry::BruteForce & bruteForce) : bruteForce_(bruteForce) {
    }

    const kernel::geometry::BruteForce & bruteForce() const {
        return bruteForce_;
    }

 private:
    kernel::geometry::BruteForce bruteForce_;
};

};  // namespace v3d::moya::device
