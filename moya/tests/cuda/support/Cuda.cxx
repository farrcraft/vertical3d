/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/cuda/support/Cuda.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>

#include <expected>
#include <stdexcept>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::tracing::cuda {

std::string unavailable() {
    v3d::moya::device::CpuDevice host(1);
    const auto device = v3d::moya::device::gpu::CudaDevice::open(host);
    return device ? std::string() : device.error().reason;
}

boost::shared_ptr<v3d::moya::device::gpu::CudaDevice> opened(v3d::moya::device::CpuDevice & host) {
    auto device = v3d::moya::device::gpu::CudaDevice::open(host);
    if (!device) {
        throw std::runtime_error(device.error().reason);
    }
    return *device;
}

};  // namespace v3d::moya::tracing::cuda
