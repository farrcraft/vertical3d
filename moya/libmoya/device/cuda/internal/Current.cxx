/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/internal/Current.h>

#include <cuda.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>

#include <expected>

namespace v3d::moya::device::cuda::internal {

Current::Current(const Driver & driver, CUcontext context) : driver_(driver), pushed_(driver.push(context)) {
}

Current::~Current() {
    if (pushed_ == CUDA_SUCCESS) {
        CUcontext popped = nullptr;
        // nothing can be done about a context the driver will not pop
        static_cast<void>(driver_.pop(&popped));
    }
}

std::expected<void, v3d::type::Failure> Current::made() const {
    if (pushed_ != CUDA_SUCCESS) {
        return driver_.failed("making the GPU's context current", pushed_);
    }
    return {};
}

};  // namespace v3d::moya::device::cuda::internal
