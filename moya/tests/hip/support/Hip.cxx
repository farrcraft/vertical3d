/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/hip/support/Hip.h>

#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <cstddef>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace v3d::moya::tracing::hip {

std::string unavailable() {
    v3d::moya::device::CpuDevice host(1);
    const auto device = v3d::moya::device::gpu::HipDevice::open(host);
    return device ? std::string() : device.error().reason;
}

boost::shared_ptr<v3d::moya::device::gpu::HipDevice> opened(v3d::moya::device::CpuDevice & host) {
    auto device = v3d::moya::device::gpu::HipDevice::open(host);
    if (!device) {
        throw std::runtime_error(device.error().reason);
    }
    return *device;
}

bool oidnFindsItsRuntime() {
#ifdef _WIN32
    return GetModuleHandleW(L"amdhip64_7.dll") != nullptr;
#else
    return true;
#endif
}

std::vector<std::string> codeObjects(const std::string & joined) {
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= joined.size()) {
        const std::size_t bar = joined.find('|', start);
        const std::size_t end = bar == std::string::npos ? joined.size() : bar;
        if (end > start) {
            out.push_back(joined.substr(start, end - start));
        }
        start = end + 1;
    }
    return out;
}

};  // namespace v3d::moya::tracing::hip
