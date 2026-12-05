/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>

/**
 * The record cases every GPU back end's suite runs on its own device. They check what a pass
 * records beside the beauty: the film's channels, Cryptomatte's layers, deep samples and LPE
 * trails. They also check the pixels an adaptive render stops. Each function is the body of a
 * case that each suite declares under its own name, and checks with Boost.Test as a case does.
 **/
namespace v3d::moya::tracing::cases {

using device::CpuDevice;
using device::gpu::GpuDevice;

/**
 * A compositing scene renders the same bytes on every run, in every channel, deep sample and
 * manifest, though its paths finish in any order.
 **/
void aRecordIsTheSameOnEveryRun(GpuDevice & gpu);

/**
 * Each pixel's trail on the GPU holds the CPU's events, in the CPU's order: the light a light
 * sample gathers before the bounce the path goes on by.
 **/
void aTrailHoldsTheCpusEvents(GpuDevice & gpu, CpuDevice & host);

/**
 * An adaptive render stops the same pixels on every run, with the same bytes, and lies near the
 * CPU's in every channel. A pixel records no Cryptomatte coverage from the pass it stops in, so
 * its layers match the CPU's.
 **/
void anAdaptiveRenderStopsTheSamePixelsOnEveryRun(GpuDevice & gpu, CpuDevice & host);

};  // namespace v3d::moya::tracing::cases
