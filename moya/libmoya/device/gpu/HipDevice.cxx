/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Earlier.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <api/type/Failure.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipTraversal.h>
#include <moya/libmoya/device/gpu/HipWork.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/device/hip/Gpu.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Region.h>
#include <moya/libmoya/device/gpu/internal/HipBuffer.h>
#include <moya/libmoya/device/gpu/internal/HipLibrary.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::device::gpu {

namespace {

/** The value of a call into the GPU, or a runtime error with its reason. **/
template <typename T>
T needed(std::expected<T, v3d::type::Failure> result) {
    if (!result) {
        throw std::runtime_error(result.error().reason);
    }
    if constexpr (!std::is_void_v<T>) {
        return std::move(*result);
    }
}

};  // namespace

HipDevice::HipDevice(CpuDevice & host, boost::shared_ptr<internal::HipLibrary> library) : host_(host), library_(std::move(library)) {
}

std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> HipDevice::open(CpuDevice & host) {
    std::expected<boost::shared_ptr<internal::HipLibrary>, v3d::type::Failure> library = internal::HipLibrary::open();
    if (!library) {
        return std::unexpected(library.error());
    }
    return boost::shared_ptr<HipDevice>(new HipDevice(host, std::move(*library)));
}

std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> HipDevice::open(CpuDevice & host, const boost::filesystem::path & library) {
    std::expected<boost::shared_ptr<internal::HipLibrary>, v3d::type::Failure> opened = internal::HipLibrary::open(library);
    if (!opened) {
        return std::unexpected(opened.error());
    }
    return boost::shared_ptr<HipDevice>(new HipDevice(host, std::move(*opened)));
}

std::string HipDevice::name() const {
    return "HIP on " + library_->gpu().name();
}

boost::shared_ptr<Buffer> HipDevice::allocate(std::size_t bytes) {
    void * address = needed(library_->gpu().allocate(bytes));
    boost::shared_ptr<Buffer> out = boost::make_shared<internal::HipBuffer>(library_, address, bytes);
    if (reinterpret_cast<std::uintptr_t>(address) % Buffer::kAlignment != 0) {
        throw std::logic_error("the GPU gave memory not aligned for kernel code");
    }
    return out;
}

void HipDevice::check(const Buffer & buffer, std::size_t bytes) {
    if (bytes > buffer.bytes()) {
        throw std::out_of_range("a copy larger than its buffer");
    }
}

void HipDevice::upload(Buffer & to, const void * from, std::size_t bytes) {
    check(to, bytes);
    needed(library_->gpu().upload(to.address(), from, bytes));
}

void HipDevice::download(const Buffer & from, void * to, std::size_t bytes) {
    check(from, bytes);
    needed(library_->gpu().download(to, from.address(), bytes));
}

void HipDevice::upload(Buffer & to, std::size_t at, const void * from, std::size_t bytes) {
    if (at > to.bytes() || bytes > to.bytes() - at) {
        throw std::out_of_range("a copy past the end of its buffer");
    }
    needed(library_->gpu().upload(static_cast<std::byte *>(to.address()) + at, from, bytes));
}

void HipDevice::copyOut(const void * from, void * to, std::size_t bytes) {
    needed(library_->gpu().download(to, from, bytes));
}

std::size_t HipDevice::available() {
    return needed(library_->gpu().available());
}

CpuDevice & HipDevice::host() {
    return host_;
}

Device::Denoising HipDevice::denoising() const {
    return Denoising { .kind = Denoising::Kind::Hip, .ordinal = 0 };
}

boost::shared_ptr<Traversal> HipDevice::traversal(const geometry::Prototypes & prototypes, const accel::Assembly & /*assembly*/) {
    return boost::make_shared<HipTraversal>(*this, prototypes);
}

boost::shared_ptr<Traversal> HipDevice::traversal(const geometry::Prototypes & prototypes, const accel::Assembly & /*assembly*/, const Earlier & earlier) {
    return boost::make_shared<HipTraversal>(*this, prototypes, dynamic_cast<const HipTraversal *>(earlier.traversal), earlier.rebuilt);
}

boost::shared_ptr<Traversal> HipDevice::bruteForce(const geometry::World & world) {
    return boost::make_shared<HipTraversal>(kernel::geometry::BruteForce { .placed = world.view() });
}

boost::shared_ptr<Work> HipDevice::work() {
    return boost::make_shared<HipWork>(*this);
}

void HipDevice::sorting(bool sorts) {
    sorting_ = sorts;
}

bool HipDevice::sorting() const {
    return sorting_;
}

std::expected<boost::shared_ptr<const hip::Code>, v3d::type::Failure> HipDevice::load(const std::vector<std::string> & paths) {
    std::expected<hip::Code *, v3d::type::Failure> loaded = library_->gpu().load(paths);
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    // the code holds the library, so it is unloaded before the library is
    const boost::shared_ptr<internal::HipLibrary> library = library_;
    return boost::shared_ptr<const hip::Code>(*loaded, [library](const hip::Code * code) {
        library->gpu().unload(const_cast<hip::Code *>(code));  // NOLINT(cppcoreguidelines-pro-type-const-cast)
    });
}

boost::shared_ptr<const hip::Hierarchies> HipDevice::build(const hip::HierarchiesInput & input, const hip::Hierarchies * earlier) {
    hip::Hierarchies * built = needed(library_->gpu().build(input, earlier));
    // the hierarchies hold the library, so they are deleted before the library is
    const boost::shared_ptr<internal::HipLibrary> library = library_;
    return boost::shared_ptr<const hip::Hierarchies>(built, [library](const hip::Hierarchies * hierarchies) {
        delete hierarchies;  // NOLINT(cppcoreguidelines-owning-memory)
    });
}

const hip::Code & HipDevice::kernels() const {
    return library_->gpu().kernels();
}

bool HipDevice::run(const hip::Code & code, const char * kernel, glm::uvec2 size, const void * params, std::size_t bytes, const std::function<bool()> * stop) {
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
            const hip::Region region { .left = left, .top = top, .width = std::min(kBlock, size.x - left), .height = std::min(kBlock, size.y - top) };
            needed(library_->gpu().launch(code, kernel, copy->address(), region));
        }
    }
    return true;
}

};  // namespace v3d::moya::device::gpu
