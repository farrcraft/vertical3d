/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The HIP library's one export. The library is built by the host's compiler, and holds every call
// into HIP's runtime. The runtime is itself loaded at run time, by name, so that the library loads
// on a machine without HIP and says why it cannot start.

#include <moya/libmoya/device/gpu/Module.h>
#include <moya/libmoya/device/hip/Module.h>
#include <moya/libmoya/device/hip/internal/RuntimeGpu.h>

#ifdef _WIN32
#define MOYA_HIP_EXPORT extern "C" __declspec(dllexport)
#else
#define MOYA_HIP_EXPORT extern "C" __attribute__((visibility("default")))
#endif

/** This library's table, which the HIP device reads when it loads it. Its GPU is a hip::Gpu. **/
MOYA_HIP_EXPORT const v3d::moya::device::gpu::Module * moya_hip_module() {
    static const v3d::moya::device::gpu::Module module { .version = v3d::moya::device::hip::kModuleVersion,
        .start = &v3d::moya::device::hip::internal::RuntimeGpu::start };
    return &module;
}
