/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/GpuDevice.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/Gpu.h>
#include <moya/libmoya/device/gpu/Region.h>
#include <moya/libmoya/device/gpu/internal/GpuBuffer.h>
#include <moya/libmoya/device/gpu/internal/GpuLibrary.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

GpuDevice::GpuDevice(CpuDevice & host, boost::shared_ptr<internal::GpuLibrary> library) : host_(host), library_(std::move(library)) {
}

const boost::shared_ptr<internal::GpuLibrary> & GpuDevice::library() const {
    return library_;
}

boost::shared_ptr<Buffer> GpuDevice::allocate(std::size_t bytes) {
    void * address = needed(library_->gpu().allocate(bytes));
    boost::shared_ptr<Buffer> out = boost::make_shared<internal::GpuBuffer>(library_, address, bytes);
    if (reinterpret_cast<std::uintptr_t>(address) % Buffer::kAlignment != 0) {
        throw std::logic_error("the GPU gave memory not aligned for kernel code");
    }
    return out;
}

void GpuDevice::check(const Buffer & buffer, std::size_t bytes) {
    if (bytes > buffer.bytes()) {
        throw std::out_of_range("a copy larger than its buffer");
    }
}

void GpuDevice::upload(Buffer & to, const void * from, std::size_t bytes) {
    check(to, bytes);
    needed(library_->gpu().upload(to.address(), from, bytes));
}

void GpuDevice::download(const Buffer & from, void * to, std::size_t bytes) {
    check(from, bytes);
    needed(library_->gpu().download(to, from.address(), bytes));
}

void GpuDevice::upload(Buffer & to, std::size_t at, const void * from, std::size_t bytes) {
    if (at > to.bytes() || bytes > to.bytes() - at) {
        throw std::out_of_range("a copy past the end of its buffer");
    }
    needed(library_->gpu().upload(static_cast<std::byte *>(to.address()) + at, from, bytes));
}

void GpuDevice::copyOut(const void * from, void * to, std::size_t bytes) {
    needed(library_->gpu().download(to, from, bytes));
}

std::size_t GpuDevice::available() {
    return needed(library_->gpu().available());
}

CpuDevice & GpuDevice::host() {
    return host_;
}

void GpuDevice::sorting(bool sorts) {
    sorting_ = sorts;
}

bool GpuDevice::sorting() const {
    return sorting_;
}

std::expected<boost::shared_ptr<const Code>, v3d::type::Failure> GpuDevice::load(const std::vector<std::string> & paths) {
    std::expected<Code *, v3d::type::Failure> loaded = library_->gpu().load(paths);
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    // the code holds the library, so it is unloaded before the library is
    const boost::shared_ptr<internal::GpuLibrary> library = library_;
    return boost::shared_ptr<const Code>(*loaded, [library](const Code * code) {
        library->gpu().unload(const_cast<Code *>(code));  // NOLINT(cppcoreguidelines-pro-type-const-cast)
    });
}

const Code & GpuDevice::kernels() const {
    return library_->gpu().kernels();
}

bool GpuDevice::run(const Code & code, const char * kernel, glm::uvec2 size, const void * params, std::size_t bytes, const std::function<bool()> * stop) {
    if (size.x == 0 || size.y == 0) {
        return true;
    }
    const boost::shared_ptr<Buffer> copy = allocate(bytes);
    upload(*copy, params, bytes);
    for (std::uint32_t top = 0; top < size.y; top += kBlock) {
        for (std::uint32_t left = 0; left < size.x; left += kBlock) {
            if (stop != nullptr && (*stop)()) {
                return false;
            }
            const Region region { .left = left, .top = top, .width = std::min(kBlock, size.x - left), .height = std::min(kBlock, size.y - top) };
            needed(library_->gpu().launch(code, kernel, copy->address(), region));
        }
    }
    return true;
}

};  // namespace v3d::moya::device::gpu
