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
#include <moya/libmoya/device/cuda/Module.h>
#include <moya/libmoya/device/gpu/CudaTraversal.h>
#include <moya/libmoya/device/gpu/CudaWork.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>
#include <moya/libmoya/device/gpu/internal/GpuLibrary.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/World.h>
#include <moya/libmoya/kernel/geometry/BruteForce.h>

#include <expected>
#include <stdexcept>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::device::gpu {

namespace {

/** The CUDA library beside the running executable. **/
boost::filesystem::path file() {
#ifdef _WIN32
    return executableDirectory() / "moya_cuda.dll";
#else
    return executableDirectory() / "moya_cuda.so";
#endif
}

};  // namespace

CudaDevice::CudaDevice(CpuDevice & host, const boost::shared_ptr<internal::GpuLibrary> & library) : GpuDevice(host, library) {
}

std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> CudaDevice::open(CpuDevice & host) {
    return open(host, file());
}

std::expected<boost::shared_ptr<CudaDevice>, v3d::type::Failure> CudaDevice::open(CpuDevice & host, const boost::filesystem::path & library) {
    std::expected<boost::shared_ptr<internal::GpuLibrary>, v3d::type::Failure> opened = internal::GpuLibrary::open(library,
        internal::GpuLibrary::Named { .what = "the CUDA library", .entry = cuda::kModuleEntry, .version = cuda::kModuleVersion });
    if (!opened) {
        return std::unexpected(opened.error());
    }
    return boost::shared_ptr<CudaDevice>(new CudaDevice(host, *opened));
}

std::string CudaDevice::name() const {
    return "CUDA on " + library()->gpu().name();
}

Device::Denoising CudaDevice::denoising() const {
    return Denoising { .kind = Denoising::Kind::Cuda, .ordinal = 0 };
}

boost::shared_ptr<Traversal> CudaDevice::traversal(const geometry::Prototypes & /*prototypes*/, const accel::Assembly & /*assembly*/) {
    throw std::logic_error("the CUDA device builds no traversal of OptiX's");
}

boost::shared_ptr<Traversal> CudaDevice::traversal(const geometry::Prototypes & /*prototypes*/, const accel::Assembly & /*assembly*/, const Earlier & /*earlier*/) {
    throw std::logic_error("the CUDA device builds no traversal of OptiX's");
}

boost::shared_ptr<Traversal> CudaDevice::bruteForce(const geometry::World & world) {
    return boost::make_shared<CudaTraversal>(kernel::geometry::BruteForce { .placed = world.view() });
}

boost::shared_ptr<Work> CudaDevice::work() {
    return boost::make_shared<CudaWork>(*this);
}

};  // namespace v3d::moya::device::gpu
