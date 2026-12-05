/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/cuda/internal/Driver.h>

#include <cuda.h>

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace v3d::moya::device::cuda::internal {

namespace {

/** The driver's file, which the platform finds by its name. **/
#ifdef _WIN32
constexpr const char * kDriver = "nvcuda.dll";
#else
constexpr const char * kDriver = "libcuda.so.1";
#endif

};  // namespace

const std::expected<Driver, v3d::type::Failure> & Driver::loaded() {
    // process-wide: CUDA's driver is loaded and started once in a process
    static const std::expected<Driver, v3d::type::Failure> kDriverLoaded = load();
    return kDriverLoaded;
}

std::unexpected<v3d::type::Failure> Driver::failed(const std::string & doing, CUresult result) const {
    const char * reason = nullptr;
    if (errorString(result, &reason) != CUDA_SUCCESS || reason == nullptr) {
        return std::unexpected(v3d::type::Failure { .reason = doing + ": CUDA's error " + std::to_string(static_cast<int>(result)) });
    }
    return std::unexpected(v3d::type::Failure { .reason = doing + ": " + reason });
}

template <typename F>
std::expected<void, v3d::type::Failure> Driver::resolve(void * library, const char * name, F & call) {
#ifdef _WIN32
    // a function's address converts to another function's type, which the call's is
    call = reinterpret_cast<F>(reinterpret_cast<void (*)()>(GetProcAddress(static_cast<HMODULE>(library), name)));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#else
    call = reinterpret_cast<F>(dlsym(library, name));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
#endif
    if (call == nullptr) {
        return v3d::type::fail(std::string("CUDA's driver has no ") + name);
    }
    return {};
}

std::expected<Driver, v3d::type::Failure> Driver::load() {
#ifdef _WIN32
    void * library = LoadLibraryA(kDriver);
    if (library == nullptr) {
        // taken before anything else can set the thread's last error
        const auto error = static_cast<int>(GetLastError());
        return v3d::type::fail(std::string("CUDA's driver, ") + kDriver + ", does not load: " + std::system_category().message(error));
    }
#else
    void * library = dlopen(kDriver, RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
        const char * why = dlerror();
        return v3d::type::fail(std::string("CUDA's driver, ") + kDriver + ", does not load: " + (why == nullptr ? std::string("the platform gives no reason") : std::string(why)));
    }
#endif
    // the driver stays loaded for the life of the process
    Driver out;
    const std::expected<void, v3d::type::Failure> found = resolve(library, "cuInit", out.init)
        .and_then([&] { return resolve(library, "cuDeviceGetCount", out.deviceCount); })
        .and_then([&] { return resolve(library, "cuDeviceGet", out.device); })
        .and_then([&] { return resolve(library, "cuDeviceGetName", out.deviceName); })
        .and_then([&] { return resolve(library, "cuDeviceGetAttribute", out.attribute); })
        .and_then([&] { return resolve(library, "cuGetErrorString", out.errorString); })
        .and_then([&] { return resolve(library, "cuDevicePrimaryCtxRetain", out.retain); })
        .and_then([&] { return resolve(library, "cuDevicePrimaryCtxRelease_v2", out.unretain); })
        .and_then([&] { return resolve(library, "cuCtxPushCurrent_v2", out.push); })
        .and_then([&] { return resolve(library, "cuCtxPopCurrent_v2", out.pop); })
        .and_then([&] { return resolve(library, "cuCtxSynchronize", out.synchronize); })
        .and_then([&] { return resolve(library, "cuMemAlloc_v2", out.allocate); })
        .and_then([&] { return resolve(library, "cuMemFree_v2", out.free); })
        .and_then([&] { return resolve(library, "cuMemcpyHtoD_v2", out.toDevice); })
        .and_then([&] { return resolve(library, "cuMemcpyDtoH_v2", out.toHost); })
        .and_then([&] { return resolve(library, "cuMemGetInfo_v2", out.memory); });
    if (!found) {
        return std::unexpected(found.error());
    }
    if (const CUresult started = out.init(0); started != CUDA_SUCCESS) {
        return out.failed("CUDA's driver does not start", started);
    }
    int devices = 0;
    if (out.deviceCount(&devices) != CUDA_SUCCESS || devices == 0) {
        return v3d::type::fail("CUDA's driver finds no GPU");
    }
    return out;
}

};  // namespace v3d::moya::device::cuda::internal
