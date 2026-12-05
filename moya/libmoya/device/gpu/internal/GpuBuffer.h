/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/gpu/internal/GpuLibrary.h>

#include <cstddef>
#include <utility>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu::internal {

/**
 * Memory on a GPU, as a GPU device's buffer. It holds the back end's library, which gives the
 * memory back when the buffer goes.
 **/
class GpuBuffer final : public Buffer {
 public:
    GpuBuffer(boost::shared_ptr<GpuLibrary> library, void * address, std::size_t bytes) : library_(std::move(library)), address_(address), bytes_(bytes) {
    }

    GpuBuffer(const GpuBuffer &) = delete;
    GpuBuffer & operator=(const GpuBuffer &) = delete;
    GpuBuffer(GpuBuffer &&) = delete;
    GpuBuffer & operator=(GpuBuffer &&) = delete;

    ~GpuBuffer() override {
        library_->gpu().release(address_);
    }

    std::size_t bytes() const override {
        return bytes_;
    }

    void * address() const override {
        return address_;
    }

 private:
    boost::shared_ptr<GpuLibrary> library_;
    void * address_;
    std::size_t bytes_;
};

};  // namespace v3d::moya::device::gpu::internal
