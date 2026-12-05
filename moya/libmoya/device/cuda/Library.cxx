/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The CUDA library's one export. The library is built by the host's compiler, and holds every call
// into CUDA's driver and OptiX. Both are loaded at run time, by name, so that the library loads on
// a machine without NVIDIA's driver and says why it cannot start.

#include <moya/libmoya/device/cuda/Module.h>
#include <moya/libmoya/device/cuda/internal/DriverGpu.h>
#include <moya/libmoya/device/gpu/Module.h>

#ifdef _WIN32
#define MOYA_CUDA_EXPORT extern "C" __declspec(dllexport)
#else
#define MOYA_CUDA_EXPORT extern "C" __attribute__((visibility("default")))
#endif

/** This library's table, which the CUDA device reads when it loads it. **/
MOYA_CUDA_EXPORT const v3d::moya::device::gpu::Module * moya_cuda_module() {
    static const v3d::moya::device::gpu::Module module { .version = v3d::moya::device::cuda::kModuleVersion,
        .start = &v3d::moya::device::cuda::internal::DriverGpu::start };
    return &module;
}
