/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Choosing.h"

#ifdef V3D_MOYA_CUDA
#include <moya/libmoya/device/gpu/CudaDevice.h>
#endif
#ifdef V3D_MOYA_HIP
#include <moya/libmoya/device/gpu/HipDevice.h>
#endif

#include <cstddef>
#include <cstdlib>
#include <string>

namespace v3d::moya::device {

namespace {

/** An environment variable's value, or empty when it is not set. **/
std::string variable(const char * name) {
#ifdef _WIN32
    char * value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, name) != 0 || value == nullptr) {
        return {};
    }
    std::string out(value);
    std::free(value);  // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
    return out;
#else
    const char * value = std::getenv(name);  // NOLINT(concurrency-mt-unsafe) - read as the devices are made, before any render
    return value == nullptr ? std::string() : std::string(value);
#endif
}

};  // namespace

Choosing Choosing::machine() {
    Choosing out;
    out.gpu = variable(kGpuVariable);
#ifdef V3D_MOYA_CUDA
    out.cuda = gpu::CudaDevice::inRuntimeDirectory();
#endif
#ifdef V3D_MOYA_HIP
    out.hip = gpu::HipDevice::inRuntimeDirectory();
#endif
    return out;
}

};  // namespace v3d::moya::device
