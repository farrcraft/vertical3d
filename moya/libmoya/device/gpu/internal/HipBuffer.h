/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/gpu/internal/HipLibrary.h>

#include <cstddef>
#include <utility>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu::internal {

/**
 * Memory on a GPU, as the HIP device's buffer. It holds the HIP library, which gives the memory
 * back when the buffer goes.
 **/
class HipBuffer final : public Buffer {
 public:
    HipBuffer(boost::shared_ptr<HipLibrary> library, void * address, std::size_t bytes) : library_(std::move(library)), address_(address), bytes_(bytes) {
    }

    HipBuffer(const HipBuffer &) = delete;
    HipBuffer & operator=(const HipBuffer &) = delete;
    HipBuffer(HipBuffer &&) = delete;
    HipBuffer & operator=(HipBuffer &&) = delete;

    ~HipBuffer() override {
        library_->gpu().release(address_);
    }

    std::size_t bytes() const override {
        return bytes_;
    }

    void * address() const override {
        return address_;
    }

 private:
    boost::shared_ptr<HipLibrary> library_;
    void * address_;
    std::size_t bytes_;
};

};  // namespace v3d::moya::device::gpu::internal
