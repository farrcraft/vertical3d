/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/geometry/internal/Displaced.h>
#include <moya/libmoya/geometry/internal/Piece.h>
#include <moya/libmoya/geometry/subdivision/Surface.h>
#include <moya/libmoya/geometry/subdivision/Tessellation.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Options.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::log {
class Logger;
};  // namespace v3d::log

namespace v3d::colour {
class Config;
};  // namespace v3d::colour

namespace v3d::moya::device {
class CpuDevice;
};  // namespace v3d::moya::device

namespace v3d::moya::geometry::internal {

/**
 * Where one place of a cut surface moves: its displacement along its tangent, its bitangent and
 * its normal, and the tangent at its first sample in the surface's own space. The bitangent is
 * the normal's cross product with the tangent, times its handedness.
 **/
struct Lift {
    glm::vec3 along { 0.0F };
    glm::vec3 tangent { 1.0F, 0.0F, 0.0F };
    float handed { 1.0F };
};

/**
 * Lifts each place above a cut surface that a material's displacement moves, run on the host
 * through a CPU device as a shading point would run it. A place belongs to the face of the first
 * triangle it is a corner of, and is lifted where the triangle is among those the displacement
 * moves. Every other place's lift is left as it was.
 *
 * Each place is shaded where it first lies among the triangles' corners, at the surface's first
 * sample. Its shading point lies where the placement puts it, with the limit's normal there as its
 * shading and geometric normal, so the program reads its position, normal and primvars as the
 * surface's own. Its tangent frame is the one Surfaces gives that point, from its `tangent` or its
 * `st`. The point has no footprint. The program runs on the device. Its images are read through a
 * texture cache of the options, and its colours are converted into ACEScg by the configuration.
 * Its groups of OSL shaders run on the host, reading the scene's spaces and camera, and a trace
 * they make meets nothing. A displacement that moves P in world space is taken into the surface's
 * own space, along the place's tangent, bitangent and normal.
 *
 * @param scene the scene the OSL shaders' services read
 * @param primvarNames the name of each primvar the piece holds, by its number
 * @param piece the surface, cut and undisplaced, as one geometry
 * @param displacement the material's displacement, of values
 * @param corners the place at each triangle's corners, three per triangle
 * @param moved whether the displacement moves each triangle
 * @param normals the limit's normal at each place, three floats each, in the surface's own space
 * @param logger where the texture cache logs, or none for it to log through a logger of its own
 * @param lifts each place's lift, one for each
 **/
void lift(device::CpuDevice & device, const v3d::colour::Config & config, const scene::Scene & scene, const std::vector<std::string> & primvarNames,
    const Piece & piece, const material::Compiled & displacement, const std::vector<std::uint32_t> & corners, const std::vector<bool> & moved,
    const std::vector<float> & normals, const glm::mat4 & placement, const texture::Options & options, const boost::shared_ptr<log::Logger> & logger,
    std::vector<Lift> & lifts);

/** Holds each lift no longer than a bound, along its own direction. True when one was longer. **/
bool heldWithin(std::vector<Lift> & lifts, float bound);

/**
 * The points of a cut surface's triangles' corners at one sample's points, each place raised by
 * its lift. The place moves along the sample's own limit normal, its first sample's tangent laid
 * flat against it, and the bitangent their cross product times its handedness. A place on a
 * shared edge takes its shared place's point after.
 **/
std::vector<glm::vec3> raised(const subdivision::Surface & surface, const subdivision::Tessellation & tessellation, const std::vector<float> & points,
    const std::vector<Lift> & lifts);

/**
 * What a surface's displacements compiled to, as text: the instructions of each, its values, the
 * files and colour spaces of its images, and which groups of OSL shaders it runs. Where the faces
 * differ, the one each face takes follows. It is empty for a surface that takes none. Two cuts
 * displaced by the same text are displaced alike.
 **/
std::string fingerprintOf(const Displaced & displaced);

};  // namespace v3d::moya::geometry::internal
