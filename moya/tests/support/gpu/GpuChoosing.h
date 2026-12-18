/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/gpu/GpuDevice.h>

#include <string>

/**
 * The cases that choose a GPU, which every GPU back end's suite runs for its own back end. Each
 * names the back end as gpuNamed() reads it, `cuda` or `hip`, and the start of its devices' names,
 * such as "HIP on ". Each function is the body of a case that each suite declares under its own
 * name, and checks with Boost.Test as a case does.
 **/
namespace v3d::moya::tracing::cases {

/** The GPU a choice names opens for a render that asks for the GPU, and is kept. **/
void theChosenGpuOpens(const std::string & backend, const std::string & named);

/** A choice of an index the machine lacks renders on the CPU, and the devices say why. **/
void anIndexTheMachineLacksRendersOnTheCpu(const std::string & backend);

/**
 * moya.exe renders a reference scene on the device --device names, and on the one the scene's
 * option names without it, with --gpu choosing the back end. Each picture holds the bytes of the
 * same render on that device, and the log names the device.
 **/
void moyaRendersOnEachDevice(device::gpu::GpuDevice & gpu, const std::string & backend, const std::string & named);

/** moya.exe asked for a GPU of an index the machine lacks renders on the CPU, and logs why. **/
void moyaRendersOnTheCpuWhenTheChosenGpuIsMissing(const std::string & backend);

};  // namespace v3d::moya::tracing::cases
