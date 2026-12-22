/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Device.h>

/**
 * The denoiser's cases, each run on the device it is given, so that every device is held to the
 * same checks. Each fills a film of 64 by 64 pixels with the same sums on every device. The film
 * holds a noisy gradient, an albedo of two halves, a normal, a summed channel and a closest one,
 * and some of its pixels no sample reached.
 **/
namespace v3d::moya::tracing::cases::denoising {

/**
 * The device's work resolves each picture of the film, the beauty's and every kind of channel's,
 * into the floats a snapshot of the film holds.
 **/
void resolvedAsASnapshotReads(device::Device & device);

/**
 * A film's beauty denoised twice, by two denoisers, gives the same bytes. The denoiser reads the
 * device's own memory, and copies its pictures to the CPU only where the device is expected to
 * have no OIDN device, which it logs.
 *
 * @param copied whether the denoiser is expected to denoise copies on the CPU
 **/
void denoisedTwiceIsTheSame(device::Device & device, bool copied = false);

/**
 * A film's beauty denoised on the device lies near the same film's beauty denoised on the CPU. The
 * root mean square of their difference is at most a hundredth of the CPU picture's mean.
 *
 * @param cpu the CPU, which denoises the same film
 **/
void nearTheCpu(device::Device & device, device::Device & cpu);

};  // namespace v3d::moya::tracing::cases::denoising
