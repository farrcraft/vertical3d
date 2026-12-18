/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <new>

namespace v3d::moya::device::internal {

/**
 * Host memory, as the CPU device's buffer. It starts zeroed, at an address aligned to
 * kAlignment. A buffer of no bytes still takes one, since an allocator that replaces the C
 * runtime's in a host's process, as TBB's proxy does, may give no memory for an aligned request
 * of none.
 **/
class HostBuffer final : public Buffer {
 public:
    explicit HostBuffer(std::size_t bytes) :
        bytes_(bytes), memory_(static_cast<std::byte *>(::operator new(std::max<std::size_t>(bytes, 1U), std::align_val_t { kAlignment }))) {
        std::memset(memory_, 0, bytes_);
    }

    HostBuffer(const HostBuffer &) = delete;
    HostBuffer & operator=(const HostBuffer &) = delete;

    ~HostBuffer() override {
        ::operator delete(memory_, std::align_val_t { kAlignment });
    }

    std::size_t bytes() const override {
        return bytes_;
    }

    void * address() const override {
        return memory_;
    }

 private:
    std::size_t bytes_;
    // address() hands kernel code a pointer it writes through, though host code holds the buffer
    // as const
    std::byte * memory_;
};

};  // namespace v3d::moya::device::internal
