/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cuda.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/cuda/internal/Driver.h>

#include <expected>

namespace v3d::moya::device::cuda::internal {

/**
 * Makes a context current on the calling thread for as long as this object lives, and then makes
 * current whatever was before. Every call into the driver from the library is made within one, so
 * that it may be made from any thread.
 **/
class Current final {
 public:
    Current(const Driver & driver, CUcontext context);
    ~Current();
    Current(const Current &) = delete;
    Current & operator=(const Current &) = delete;
    Current(Current &&) = delete;
    Current & operator=(Current &&) = delete;

    /** Why the context was not made current, or success. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> made() const;

 private:
    const Driver & driver_;
    CUresult pushed_;
};

};  // namespace v3d::moya::device::cuda::internal
