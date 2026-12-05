/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cuda.h>

#include <api/type/Failure.h>

#include <expected>
#include <string>

namespace v3d::moya::device::cuda::internal {

/**
 * NVIDIA's CUDA driver and the calls the CUDA library makes through it, looked up by name, so that
 * the library links nothing from CUDA and loads on a machine without NVIDIA's driver.
 *
 * cuda.h names some calls by a macro for their current version, such as cuMemAlloc for
 * cuMemAlloc_v2. Each member has the type of the call cuda.h names, and is looked up by the
 * versioned name that macro gives.
 **/
class Driver {
 public:
    decltype(&::cuInit) init { nullptr };
    decltype(&::cuDeviceGetCount) deviceCount { nullptr };
    decltype(&::cuDeviceGet) device { nullptr };
    decltype(&::cuDeviceGetName) deviceName { nullptr };
    decltype(&::cuDeviceGetAttribute) attribute { nullptr };
    decltype(&::cuGetErrorString) errorString { nullptr };
    decltype(&::cuDevicePrimaryCtxRetain) retain { nullptr };
    decltype(&::cuDevicePrimaryCtxRelease) unretain { nullptr };
    decltype(&::cuCtxPushCurrent) push { nullptr };
    decltype(&::cuCtxPopCurrent) pop { nullptr };
    decltype(&::cuCtxSynchronize) synchronize { nullptr };
    decltype(&::cuMemAlloc) allocate { nullptr };
    decltype(&::cuMemFree) free { nullptr };
    decltype(&::cuMemcpyHtoD) toDevice { nullptr };
    decltype(&::cuMemcpyDtoH) toHost { nullptr };
    decltype(&::cuMemGetInfo) memory { nullptr };

    /**
     * The driver, loaded and started once, at the first call, and kept for the life of the
     * process. It is found by its name through the platform's search, since NVIDIA's driver
     * installs it where the platform looks.
     *
     * @return the driver, or why it cannot be used: it does not load, lacks a call, does not
     *         start or finds no GPU
     **/
    static const std::expected<Driver, v3d::type::Failure> & loaded();

    /** A failure with what a call was doing and the driver's reason for its result. **/
    std::unexpected<v3d::type::Failure> failed(const std::string & doing, CUresult result) const;

 private:
    /** Loads and starts the driver. **/
    static std::expected<Driver, v3d::type::Failure> load();

    /** Looks up a call of the driver by name. **/
    template <typename F>
    static std::expected<void, v3d::type::Failure> resolve(void * library, const char * name, F & call);
};

};  // namespace v3d::moya::device::cuda::internal
