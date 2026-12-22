/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/HipDevice.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::tracing::hip {

/** The exit code that tells ctest the suite was skipped. **/
inline constexpr int kSkipped = 77;

/**
 * Why the suite cannot run on this machine, or nothing when it can. It can when a HIP device
 * opens: the HIP library beside the suite loads, ROCm's runtime finds a GPU, and the GPU runs one
 * of the device's code objects.
 **/
std::string unavailable();

/** A HIP device, with host work on the given CPU. Throws with the reason when none opens. **/
boost::shared_ptr<v3d::moya::device::gpu::HipDevice> opened(v3d::moya::device::CpuDevice & host);

/**
 * Whether the process holds the HIP runtime OIDN's HIP device looks for, HIP 7. A HIP device that
 * opened on Windows may have loaded a driver's HIP 6 instead. Called once a device has opened.
 **/
bool oidnFindsItsRuntime();

/** The code objects a build compiled from one source, one for each GPU target, by their paths. **/
std::vector<std::string> codeObjects(const std::string & joined);

};  // namespace v3d::moya::tracing::hip
