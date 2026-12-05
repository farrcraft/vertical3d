/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <hip/hip_runtime_api.h>

#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::hip::internal {

/**
 * ROCm's HIP runtime and the calls the HIP library makes through it, looked up by name, so that the
 * library links nothing from HIP and loads on a machine without it.
 **/
class Runtime {
 public:
    // hipMalloc is overloaded for typed pointers, so its plain form is named
    using Allocate = hipError_t (*)(void **, std::size_t);
    // HIP deprecates its calls on contexts, and HIP RT still takes the GPU's primary context.
    // Naming a deprecated call draws a warning, so these two types are spelled out.
    using Retain = hipError_t (*)(hipCtx_t *, hipDevice_t);
    using Release = hipError_t (*)(hipDevice_t);

    decltype(&::hipInit) init { nullptr };
    decltype(&::hipGetDeviceCount) deviceCount { nullptr };
    decltype(&::hipDeviceGet) device { nullptr };
    decltype(&::hipSetDevice) current { nullptr };
    decltype(&::hipDeviceGetName) deviceName { nullptr };
    decltype(&::hipGetErrorString) errorString { nullptr };
    decltype(&::hipModuleLoadData) loadData { nullptr };
    decltype(&::hipModuleUnload) unload { nullptr };
    decltype(&::hipModuleGetFunction) function { nullptr };
    decltype(&::hipModuleLaunchKernel) launch { nullptr };
    decltype(&::hipDeviceSynchronize) synchronize { nullptr };
    decltype(&::hipDeviceSetLimit) limit { nullptr };
    Allocate allocate { nullptr };
    decltype(&::hipFree) free { nullptr };
    decltype(&::hipMemcpyHtoD) toDevice { nullptr };
    decltype(&::hipMemcpyDtoH) toHost { nullptr };
    decltype(&::hipMemGetInfo) memory { nullptr };
    Retain retain { nullptr };
    Release unretain { nullptr };

    /** The file the runtime was loaded from. **/
    boost::filesystem::path file;

    /**
     * The runtime, loaded and started once, at the first call, and kept for the life of the
     * process. The runtime the build was compiled against is tried first, and then the runtime of
     * that name the platform finds, such as one a driver installs.
     *
     * @return the runtime, or why it cannot be used: it does not load, lacks a call, does not
     *         start or finds no GPU
     **/
    static const std::expected<Runtime, v3d::type::Failure> & loaded();

    /** A failure with what a call was doing and the runtime's reason for its result. **/
    std::unexpected<v3d::type::Failure> failed(const std::string & doing, hipError_t result) const;

 private:
    /** Loads and starts the runtime. **/
    static std::expected<Runtime, v3d::type::Failure> load();

    /** A shared library by its path, or by its name alone through the platform's search. **/
    static std::expected<void *, v3d::type::Failure> open(const std::string & named);

    /** Looks up a call of a library by name. **/
    template <typename F>
    static std::expected<void, v3d::type::Failure> resolve(void * library, const char * name, F & call);
};

};  // namespace v3d::moya::device::hip::internal
