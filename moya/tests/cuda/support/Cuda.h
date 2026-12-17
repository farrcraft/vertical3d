/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/CudaDevice.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::tracing::cuda {

/** The exit code that tells ctest the suite was skipped. **/
inline constexpr int kSkipped = 77;

/**
 * Why the suite cannot run on this machine, or nothing when it can. It can when a CUDA device
 * opens: the CUDA library beside the suite loads, CUDA's driver finds a GPU, OptiX loads from the
 * driver, and the GPU runs the device's module of programs.
 **/
std::string unavailable();

/** A CUDA device, with host work on the given CPU. Throws with the reason when none opens. **/
boost::shared_ptr<v3d::moya::device::gpu::CudaDevice> opened(v3d::moya::device::CpuDevice & host);

};  // namespace v3d::moya::tracing::cuda
