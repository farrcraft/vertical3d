/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/Code.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>

/**
 * The cases every GPU back end's suite runs on its own device. Each function is the body of a case
 * that each suite declares under its own name, and checks with Boost.Test as a case does.
 *
 * A function that takes launches runs the programs of Launches.h, as the suite's own build of them
 * loaded onto the device. One that takes values runs the program of Values.h.
 **/
namespace v3d::moya::tracing::cases {

using device::CpuDevice;
using device::gpu::Code;
using device::gpu::GpuDevice;

/** A launch runs each pixel of images of several sizes once, partial blocks included. **/
void aLaunchRunsEveryPixelOnce(GpuDevice & gpu, const Code & launches);

/** A launch over an image with no pixels runs nothing. **/
void anImageWithNoPixelsRunsNothing(GpuDevice & gpu, const Code & launches);

/** A launch whose stop never answers true runs every pixel once, and says so. **/
void aLaunchThatIsNotStoppedRunsEveryPixel(GpuDevice & gpu, const Code & launches);

/** A launch stopped at its start runs no block. **/
void aLaunchStoppedAtItsStartRunsNoBlock(GpuDevice & gpu, const Code & launches);

/** A launch stopped at its third block runs the two before it whole, and no pixel of any other. **/
void aLaunchStopsBetweenBlocks(GpuDevice & gpu, const Code & launches);

/** A launch gives the same bytes on every run, and they are the host's. **/
void everyRunGivesOnePicture(GpuDevice & gpu, const Code & launches);

/** A buffer gives back what was copied into it. **/
void aBufferReturnsWhatWasCopiedIn(GpuDevice & gpu);

/** A copy larger than its buffer is refused, both ways. **/
void aCopyLargerThanItsBufferIsRefused(GpuDevice & gpu);

/** Every buffer is aligned for kernel code. **/
void everyBufferIsAlignedForKernelCode(GpuDevice & gpu);

/** Host work runs on the CPU the device was opened with, and a new work counts nothing. **/
void hostWorkRunsOnTheGivenCpu(GpuDevice & gpu, CpuDevice & host);

/** Rays traced on the GPU through the brute-force traversal meet a triangle as on the CPU. **/
void aWorkTracesByBruteForce(GpuDevice & gpu);

/**
 * The BSDF library, light sampling and the ZSobol sequence, run on the GPU for fixed inputs, give
 * the CPU's values. The sequence is integer arithmetic and agrees exactly.
 **/
void valuesAgreeWithTheCpu(GpuDevice & gpu, const Code & values);

};  // namespace v3d::moya::tracing::cases
