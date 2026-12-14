/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/film/PixelFilter.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/integrate/Covered.h>
#include <moya/libmoya/kernel/integrate/Expressions.h>
#include <moya/libmoya/kernel/integrate/FirstHit.h>
#include <moya/libmoya/kernel/integrate/Settings.h>
#include <moya/libmoya/kernel/integrate/Trail.h>
#include <moya/libmoya/kernel/light/Lights.h>
#include <moya/libmoya/kernel/sample/ZSobol.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/volume/Volumes.h>

#include <cstdint>

namespace v3d::moya::kernel::integrate {

/**
 * What the integrator's kernel function reads beside its traversal and texture access: the film,
 * the pixel filter, the camera and the sampler. Then the scene's surfaces, volumes and lights, the
 * RGB-to-spectrum table, the albedo table that energy compensation reads, and the settings. A
 * pass adds the samples from first, count of them, to each pixel. The samples fall in runs of
 * run, counted from sample zero. The first half of each run goes to the half beauty too, so the
 * film is the same however the samples are split into passes. firstHits names the channels
 * each camera ray fills where it first meets the scene, and features those a denoiser reads.
 * trail holds kTrailSteps steps for each pixel, row by row, where sample zero records its events,
 * or is empty to record none. expressions are the render's light path expressions. covered holds
 * count records for each pixel, row by row, where each camera sample of the pass records what it
 * covers, or is empty to record none.
 *
 * slots holds what each path records in the film's channels, on a device that adds a pass's
 * samples to their pixels once their paths end. It is one row, a pixel of the film's layout for
 * each path's slot. It is empty on a device that adds each sample as its path ends, whose paths
 * record into the film itself.
 *
 * guide is the field that guides the pass's paths, which they train as they end while it
 * trains(). Its tree over space is empty when the render is not guided. Once it is frozen, or
 * when the render is not guided, the paths keep nothing for it.
 **/
struct PathInputs {
    film::Pixels pixels;
    film::PixelFilter filter;
    camera::Camera camera;
    sample::ZSobol sampler;
    surface::Surfaces surfaces;
    volume::Volumes volumes;
    light::Lights lights;
    spectrum::RgbTable table;
    bsdf::Albedos albedos;
    Settings settings;
    std::uint32_t first { 0 };
    std::uint32_t count { 0 };
    std::uint32_t run { 1 };
    Array<FirstHit> firstHits;
    Array<FirstHit> features;
    Array<Step> trail;
    Expressions expressions;
    Array<Covered> covered;
    film::Pixels slots;
    guide::Field guide;
};

};  // namespace v3d::moya::kernel::integrate
