/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// A library that stands in for HIP's runtime where the HIP library chooses one. It exports each
// call the HIP library looks up, and answers those the choice makes. Built with no GPU it finds
// none. Built with V3D_STAND_IN_GPU, the target of a GPU, it finds that GPU, and is a HIP 6.2 that
// loads no code for it. The choice passes over both, so no case runs a kernel on one.

#include <hip/hip_runtime_api.h>

#include <cstddef>
#include <string_view>

namespace {

/** HIP 6.2, as HIP numbers a version. **/
constexpr int kVersion = 60200000;

#ifdef V3D_STAND_IN_GPU
constexpr int kDevices = 1;
constexpr std::string_view kTarget = V3D_STAND_IN_GPU;
#else
constexpr int kDevices = 0;
constexpr std::string_view kTarget;
#endif

/** Writes text with its terminator over the start of a buffer that is long enough. **/
void write(std::string_view text, char * to) {
    to[text.copy(to, text.size())] = '\0';
}

};  // namespace

hipError_t hipInit(unsigned int /*flags*/) {
    return hipSuccess;
}

hipError_t hipGetDeviceCount(int * count) {
    *count = kDevices;
    return hipSuccess;
}

hipError_t hipDeviceGet(hipDevice_t * device, int ordinal) {
    *device = ordinal;
    return hipSuccess;
}

hipError_t hipDeviceGetName(char * name, int /*len*/, hipDevice_t /*device*/) {
    write("Stand-in GPU", name);
    return hipSuccess;
}

hipError_t hipGetDevicePropertiesR0600(hipDeviceProp_tR0600 * prop, int /*deviceId*/) {
    write(kTarget, static_cast<char *>(prop->gcnArchName));
    return hipSuccess;
}

hipError_t hipRuntimeGetVersion(int * runtimeVersion) {
    *runtimeVersion = kVersion;
    return hipSuccess;
}

hipError_t hipDriverGetVersion(int * driverVersion) {
    *driverVersion = kVersion;
    return hipSuccess;
}

hipError_t hipSetDevice(int /*deviceId*/) {
    return hipSuccess;
}

const char * hipGetErrorString(hipError_t /*hipError*/) {
    return "the stand-in refuses";
}

hipError_t hipModuleLoadData(hipModule_t * /*module*/, const void * /*image*/) {
    return hipErrorNoBinaryForGpu;
}

// looked up as the runtime loads, and never called

hipError_t hipModuleUnload(hipModule_t /*module*/) {
    return hipErrorNotSupported;
}

hipError_t hipModuleGetFunction(hipFunction_t * /*function*/, hipModule_t /*module*/, const char * /*kname*/) {
    return hipErrorNotSupported;
}

hipError_t hipModuleLaunchKernel(hipFunction_t /*f*/, unsigned int /*gridDimX*/, unsigned int /*gridDimY*/, unsigned int /*gridDimZ*/, unsigned int /*blockDimX*/,
    unsigned int /*blockDimY*/, unsigned int /*blockDimZ*/, unsigned int /*sharedMemBytes*/, hipStream_t /*stream*/, void ** /*kernelParams*/, void ** /*extra*/) {
    return hipErrorNotSupported;
}

hipError_t hipDeviceSynchronize() {
    return hipErrorNotSupported;
}

hipError_t hipDeviceSetLimit(enum hipLimit_t /*limit*/, std::size_t /*value*/) {
    return hipErrorNotSupported;
}

hipError_t hipMalloc(void ** /*ptr*/, std::size_t /*size*/) {
    return hipErrorNotSupported;
}

hipError_t hipFree(void * /*ptr*/) {
    return hipErrorNotSupported;
}

hipError_t hipMemcpyHtoD(void * /*dst*/, const void * /*src*/, std::size_t /*sizeBytes*/) {
    return hipErrorNotSupported;
}

hipError_t hipMemcpyDtoH(void * /*dst*/, void * /*src*/, std::size_t /*sizeBytes*/) {
    return hipErrorNotSupported;
}

hipError_t hipMemGetInfo(std::size_t * /*free*/, std::size_t * /*total*/) {
    return hipErrorNotSupported;
}

hipError_t hipDevicePrimaryCtxRetain(hipCtx_t * /*pctx*/, hipDevice_t /*dev*/) {
    return hipErrorNotSupported;
}

hipError_t hipDevicePrimaryCtxRelease(hipDevice_t /*dev*/) {
    return hipErrorNotSupported;
}
