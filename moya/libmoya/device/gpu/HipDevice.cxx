/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/Earlier.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/gpu/HipTraversal.h>
#include <moya/libmoya/device/gpu/HipWork.h>
#include <moya/libmoya/device/gpu/internal/GpuLibrary.h>
#include <moya/libmoya/device/hip/Gpu.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Module.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <cstdint>
#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu {

boost::filesystem::path HipDevice::inRuntimeDirectory() {
#ifdef _WIN32
    return runtimeDirectory() / "moya_hip.dll";
#else
    return runtimeDirectory() / "moya_hip.so";
#endif
}

// the HIP library's table starts a hip::Gpu, and the library's version was checked as it opened
HipDevice::HipDevice(CpuDevice & host, const boost::shared_ptr<internal::GpuLibrary> & library) :
    GpuDevice(host, library), hip_(static_cast<hip::Gpu &>(library->gpu())) {
}

std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> HipDevice::open(CpuDevice & host) {
    return open(host, inRuntimeDirectory());
}

std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> HipDevice::open(CpuDevice & host, const boost::filesystem::path & library, std::uint32_t index) {
    std::expected<boost::shared_ptr<internal::GpuLibrary>, v3d::type::Failure> opened = internal::GpuLibrary::open(library,
        internal::GpuLibrary::Named { .what = "the HIP library", .entry = hip::kModuleEntry, .version = hip::kModuleVersion, .index = index });
    if (!opened) {
        return std::unexpected(opened.error());
    }
    return boost::shared_ptr<HipDevice>(new HipDevice(host, *opened));
}

std::string HipDevice::name() const {
    return "HIP on " + hip_.name();
}

Device::Denoising HipDevice::denoising() const {
    return Denoising { .kind = Denoising::Kind::Hip, .ordinal = static_cast<int>(library()->index()), .refused = hip_.undenoised() };
}

boost::shared_ptr<Traversal> HipDevice::traversal(const geometry::Prototypes & prototypes, const accel::Assembly & /*assembly*/) {
    return boost::make_shared<HipTraversal>(*this, prototypes);
}

boost::shared_ptr<Traversal> HipDevice::traversal(const geometry::Prototypes & prototypes, const accel::Assembly & /*assembly*/, const Earlier & earlier) {
    return boost::make_shared<HipTraversal>(*this, prototypes, dynamic_cast<const HipTraversal *>(earlier.traversal), earlier.rebuilt);
}

void HipDevice::building(Building /*building*/) {
}

boost::shared_ptr<Traversal> HipDevice::bruteForce(const geometry::World & world) {
    return boost::make_shared<HipTraversal>(kernel::geometry::BruteForce { .placed = world.view() });
}

boost::shared_ptr<Work> HipDevice::work() {
    return boost::make_shared<HipWork>(*this);
}

boost::shared_ptr<const hip::Hierarchies> HipDevice::build(const hip::HierarchiesInput & input, const hip::Hierarchies * earlier) {
    hip::Hierarchies * built = needed(hip_.build(input, earlier));
    // the hierarchies hold the library, so they are deleted before the library is
    const boost::shared_ptr<internal::GpuLibrary> held = library();
    return boost::shared_ptr<const hip::Hierarchies>(built, [held](const hip::Hierarchies * hierarchies) {
        delete hierarchies;  // NOLINT(cppcoreguidelines-owning-memory)
    });
}

};  // namespace v3d::moya::device::gpu
