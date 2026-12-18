/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/gpu/CudaDevice.h>

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/accel/Assembly.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/Earlier.h>
#include <moya/libmoya/device/Traversal.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/device/cuda/CallablesInput.h>
#include <moya/libmoya/device/cuda/Gpu.h>
#include <moya/libmoya/device/cuda/Module.h>
#include <moya/libmoya/device/cuda/Structures.h>
#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/CudaTraversal.h>
#include <moya/libmoya/device/gpu/CudaWork.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/gpu/internal/GpuLibrary.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <cstdint>
#include <expected>
#include <span>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu {

boost::filesystem::path CudaDevice::inRuntimeDirectory() {
#ifdef _WIN32
    return runtimeDirectory() / "moya_cuda.dll";
#else
    return runtimeDirectory() / "moya_cuda.so";
#endif
}

CudaDevice::CudaDevice(CpuDevice & host, const boost::shared_ptr<internal::GpuLibrary> & library) :
    GpuDevice(host, library), cuda_(static_cast<cuda::Gpu &>(library->gpu())) {
}

std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> CudaDevice::open(CpuDevice & host) {
    return open(host, inRuntimeDirectory());
}

std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> CudaDevice::open(CpuDevice & host, const boost::filesystem::path & library, std::uint32_t index) {
    std::expected<boost::shared_ptr<internal::GpuLibrary>, v3d::type::Failure> opened = internal::GpuLibrary::open(library,
        internal::GpuLibrary::Named { .what = "the CUDA library", .entry = cuda::kModuleEntry, .version = cuda::kModuleVersion, .index = index });
    if (!opened) {
        return std::unexpected(opened.error());
    }
    return boost::shared_ptr<CudaDevice>(new CudaDevice(host, *opened));
}

std::string CudaDevice::name() const {
    return "CUDA on " + library()->gpu().name();
}

Device::Denoising CudaDevice::denoising() const {
    return Denoising { .kind = Denoising::Kind::Cuda, .ordinal = static_cast<int>(library()->index()) };
}

boost::shared_ptr<Traversal> CudaDevice::traversal(const geometry::Prototypes & prototypes, const accel::Assembly & /*assembly*/) {
    return boost::make_shared<CudaTraversal>(*this, prototypes, nullptr, std::span<const std::uint32_t> {});
}

boost::shared_ptr<Traversal> CudaDevice::traversal(const geometry::Prototypes & prototypes, const accel::Assembly & /*assembly*/, const Earlier & earlier) {
    return boost::make_shared<CudaTraversal>(*this, prototypes, dynamic_cast<const CudaTraversal *>(earlier.traversal), earlier.rebuilt);
}

boost::shared_ptr<Traversal> CudaDevice::bruteForce(const geometry::World & world) {
    return boost::make_shared<CudaTraversal>(kernel::geometry::BruteForce { .placed = world.view() });
}

boost::shared_ptr<Work> CudaDevice::work() {
    return boost::make_shared<CudaWork>(*this);
}

void CudaDevice::building(Building building) {
    building_ = building == Building::Updating ? cuda::Building::Updating : cuda::Building::Tracing;
}

cuda::Building CudaDevice::building() const {
    return building_;
}

boost::shared_ptr<cuda::Structures> CudaDevice::build(const cuda::StructuresInput & input, cuda::Structures * earlier) {
    cuda::Structures * built = needed(cuda_.build(input, earlier));
    // the structures hold the library, so they are deleted before the library is
    const boost::shared_ptr<internal::GpuLibrary> held = library();
    return boost::shared_ptr<cuda::Structures>(built, [held](const cuda::Structures * structures) {
        delete structures;  // NOLINT(cppcoreguidelines-owning-memory)
    });
}

std::expected<void, v3d::type::Failure> CudaDevice::callables(const cuda::CallablesInput & input) {
    return cuda_.callables(input);
}

};  // namespace v3d::moya::device::gpu
