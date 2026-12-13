/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <string>
#include <utility>

/** How long the benchmark's shaders and materials take to compile. **/
namespace v3d::moya::bench {

/**
 * Compiles an OSL source into an .oso beside it, as oslc does, and gives the fastest of some
 * compilations, in seconds, and the .oso's path.
 *
 * @throws std::runtime_error when moya_osl cannot be loaded, the source does not compile, or the
 *         .oso cannot be written
 **/
std::pair<double, std::string> compiledSource(const std::string & source, std::uint32_t repeats);

/**
 * The fastest of some compilations of a material of a scene, in seconds. Each compilation is let
 * go outside its time. An OSL material's compilation builds its group and has LLVM compile it.
 *
 * @throws std::runtime_error when the material compiles with a report, such as an OSL group that
 *         is not made
 **/
double compiledMaterial(const material::Library & library, const scene::Scene & scene, const std::string & name, std::uint32_t repeats);

};  // namespace v3d::moya::bench
