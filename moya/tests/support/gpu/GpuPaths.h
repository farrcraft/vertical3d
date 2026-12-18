/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/gpu/GpuDevice.h>

/**
 * The pass cases every GPU back end's suite runs on its own device: passes of the integrator
 * through the GPU layer's schedule, held to their own bytes from run to run. Each function is the
 * body of a case that each suite declares under its own name, and checks with Boost.Test as a case
 * does.
 **/
namespace v3d::moya::tracing::cases {

using device::gpu::GpuDevice;

/** A render gives the same bytes on every run, though its paths finish in any order. **/
void aPictureIsTheSameOnEveryRun(GpuDevice & gpu);

/**
 * The paths the surface stage shades are sorted by material, and the order never reaches the
 * picture: a scene of many materials gives the same bytes sorted and unsorted. One of the scenes
 * generates paths again after they miss a page.
 **/
void sortingByMaterialLeavesThePicture(GpuDevice & gpu);

/**
 * A scene whose textures exceed the GPU's pool of pages renders the bytes a pool that holds them
 * all gives. Paths that miss a page are generated again once it is loaded.
 **/
void aSmallPoolRendersAsOneThatHoldsEveryPage(GpuDevice & gpu);

/**
 * A sample that reads more pages than the pool holds can never finish, so the render is refused
 * with that reason.
 **/
void aSampleWhosePagesDoNotFitIsRefused(GpuDevice & gpu);

// an RGB build carries no wavelengths, and compiles none of what compares pictures
#ifndef MOYA_RGB

/**
 * A guided render on the GPU draws from a field it trains, so it differs from the render that is
 * not guided. It agrees with the CPU's guided render within kAllowed, and gives the same bytes on
 * every run.
 **/
void aGuidedRenderAgreesWithTheCpus(GpuDevice & gpu);

/**
 * The field a guided render trains on the GPU takes what the CPU's takes. A light sample's light
 * reaches a GPU's path after the stage that took it, and is still not counted as light that
 * arrived along the direction the path left that point by.
 **/
void aGuidedRenderTrainsTheCpusField(GpuDevice & gpu);

/**
 * Manifold walks on a GPU find the caustic volumes-glass.rib's distant light casts through its
 * glass and the liquid inside it, so the floor under the ball is brighter than without them. The
 * render agrees with the CPU's within kAllowed, and gives the same bytes on every run.
 **/
void aWalkedRenderAgreesWithTheCpus(GpuDevice & gpu);

#endif

};  // namespace v3d::moya::tracing::cases
