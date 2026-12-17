/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/gpu/GpuDevice.h>

#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The texture cases every GPU back end's suite runs on its own device: lookups through the GPU
 * layer's pool of pages against the CPU's texture access. Each function is the body of a case
 * that each suite declares under its own name, and checks with Boost.Test as a case does.
 *
 * Each case opens its own device, since the textures it makes are opened on it. The lookups are
 * made by the program moya_lookups, from the suite's own build of the lookup program, which
 * reads Lookups.h's parameters.
 **/
namespace v3d::moya::tracing::cases {

using device::CpuDevice;
using device::gpu::GpuDevice;

/** Opens a device of the suite's back end, with host work on the given CPU, or throws why not. **/
using Opening = std::function<boost::shared_ptr<GpuDevice>(CpuDevice & host)>;

/**
 * Every lookup through the GPU's pages reads the texels the CPU's access reads, over two textures
 * whose levels end part way through a page. The first run misses every page and the second reads
 * them all.
 *
 * @param program the paths of the lookup program, as the device loads code
 **/
void texturesReadWhatTheCpuReads(const Opening & opening, const std::vector<std::string> & program);

/**
 * A pool far smaller than the texture it reads still gives every lookup the CPU's texels. Pages
 * read longest ago make room for those requested, and a run whose requests do not fit makes fewer
 * lookups at a time.
 *
 * @param program the paths of the lookup program, as the device loads code
 **/
void aSmallPoolReadsWhatTheCpuReads(const Opening & opening, const std::vector<std::string> & program);

};  // namespace v3d::moya::tracing::cases
