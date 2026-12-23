/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <hip/hip_runtime_api.h>

#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device::hip::internal {

/**
 * AMD's HIP runtime and the calls the HIP library makes through it, looked up by name, so that the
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
    decltype(&::hipGetDevicePropertiesR0600) properties { nullptr };
    decltype(&::hipRuntimeGetVersion) runtimeVersion { nullptr };
    decltype(&::hipDriverGetVersion) driverVersion { nullptr };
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

    /** The runtime's version, as HIP numbers it: 60241512 is 6.2.41512. **/
    int version { 0 };

    /** Whether a GPU of a runtime's runs the device's kernels, or why it does not. **/
    using Runs = std::function<std::expected<void, v3d::type::Failure>(const Runtime &, hipDevice_t)>;

    /** The file beside the HIP library that names runtimes to try in place of the usual ones. **/
    static constexpr const char * kList = "moya_hip_runtimes.txt";

    /**
     * The runtimes to try, in order. They are the lines of the file kList in the HIP library's
     * directory, which a build tree holds and a release does not. Without it they are the
     * driver's HIP 7 and then its HIP 6 on Windows, and HIP 7 elsewhere.
     *
     * A name with no directory is a file of the system's directory on Windows, so that the search
     * path never supplies it. Elsewhere it is a file beside the HIP library, or else the one the
     * platform finds by that name.
     **/
    static std::vector<boost::filesystem::path> wanted(const boost::filesystem::path & directory);

    /**
     * The first of a list of runtimes that loads, starts, and has a GPU that runs the device's
     * kernels. A runtime that was loaded is never unloaded, even when it is passed over, since one
     * that has started may not be safe to unload.
     *
     * @return the runtime, or why each cannot be used
     **/
    static std::expected<Runtime, v3d::type::Failure> first(const std::vector<boost::filesystem::path> & files, const Runs & runs);

    /** The runtime's major version, such as 6. **/
    int major() const;

    /** The runtime's file name and version, such as `amdhip64_6.dll 6.2.41512`. **/
    std::string name() const;

    /** A failure with what a call was doing and the runtime's reason for its result. **/
    std::unexpected<v3d::type::Failure> failed(const std::string & doing, hipError_t result) const;

 private:
    /** Loads and starts a runtime. **/
    static std::expected<Runtime, v3d::type::Failure> load(const boost::filesystem::path & named);

    /** A shared library by its path, or by its name alone through the platform's search. **/
    static std::expected<void *, v3d::type::Failure> open(const boost::filesystem::path & named);

    /** Looks up a call of a library by name. **/
    template <typename F>
    static std::expected<void, v3d::type::Failure> resolve(void * library, const char * name, F & call);
};

};  // namespace v3d::moya::device::hip::internal
