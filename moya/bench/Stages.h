/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Scene.h>

#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/stage.h>

#include <string>

/** The benchmark's scenes written as USD stages, for the delegate to read. **/
namespace v3d::moya::bench {

/**
 * A stage in memory that holds what a benchmark scene holds, so the delegate makes the same
 * scene from it. It writes the kinds the benchmark's scenes use, and fails on any other.
 *
 * - **A geometry placed once in the world** is a `Mesh` or `BasisCurves` prim at the place of its
 *   instance's name. A geometry placed more often, or in a group, is a prototype under the
 *   abstract `/Prototypes`, and each of its instances an instanceable prim that references it. A
 *   group is a prototype too, whose instances are its members.
 * - **A mesh** has no subdivision. Its primvars of two floats are texture coordinates.
 * - **Curves** are cubic or linear, of their basis, with a constant width and no normals, so they
 *   are round.
 * - **A transform** is one matrix op, and moving points and transforms are samples at the times of
 *   their samples, in frames from frame 0.
 * - **A camera** looks down -z, so its transform is moya's with its z turned round. A perspective
 *   camera's field of view is its aperture over its focal length, and an orthographic camera's
 *   aperture spans the screen window moya gives a square frame. A camera with a screen window of
 *   its own fails.
 * - **A material** is a MaterialX network of its surface shader and the shader's constant inputs,
 *   under `/Looks`.
 * - **A light** is UsdLux's of its kind, with its transform, intensity and size. Every other term
 *   is UsdLux's default, which is moya's.
 * - **The options** are a settings prim, `/Render/settings`, of their resolution, their samples as
 *   `moya:samples`, and their camera.
 *
 * Each prim at the world's level is under `/World`, by its object's name with every character
 * that is not a letter or a digit made an underscore.
 *
 * @throws std::invalid_argument when the scene holds a kind, a primvar or an input type the stage
 *         cannot write
 **/
PXR_NS::UsdStageRefPtr stageOf(const scene::Scene & scene);

/** The path of the prim at the world's level that an object of a name is written as. **/
PXR_NS::SdfPath worldPath(const std::string & name);

/** The path of a material's prim, and of the shader prim of its surface. **/
PXR_NS::SdfPath materialPath(const std::string & material);
PXR_NS::SdfPath shaderPath(const std::string & material, const std::string & shader);

/** The path of the settings prim the options are written as. **/
PXR_NS::SdfPath settingsPath();

};  // namespace v3d::moya::bench
