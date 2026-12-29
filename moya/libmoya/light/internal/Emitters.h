/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/light/Shading.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <functional>
#include <map>
#include <vector>

namespace v3d::moya::light::internal {

/**
 * Calls found with every chain of instances from a group's members that places a geometry, by
 * the instances' places among the prototypes', outermost first, and the geometry's place among
 * the prototypes'. A chain deeper than kernel::geometry::kInstanceDepth places nothing, as a
 * traversal leaves it out.
 **/
void chains(const geometry::Prototypes & prototypes, const std::vector<std::uint32_t> & members, std::vector<std::uint32_t> & chain,
    const std::function<void(const std::vector<std::uint32_t> &, std::uint32_t)> & found);

/**
 * The instance whose list a chain of instances takes its materials from, by its place among the
 * prototypes': the innermost that names any, or kernel::surface::kNoInstance.
 **/
std::uint32_t namingOf(const geometry::Prototypes & prototypes, const std::vector<std::uint32_t> & placed);

/**
 * The light an emitting material makes: OpenPBR's emission luminance in its emission colour,
 * which camera rays see, in ACEScg. A flattened material holds its surface node's emission there.
 * It is an object, not a light of the scene, and names the material. placed is the chain of
 * instances that places its geometry, by their places among the prototypes'. The light emits from
 * both faces where the innermost is double-sided, and is lightless where any of them is. A material
 * that is neither layered nor flattened, or emits no luminance, makes none.
 *
 * A material whose emission is shaded makes a shaded light. A closured one makes it only where its
 * group may emit and the shading's texture access runs groups, so a device that runs no OSL makes
 * none. The materials are the shading's surfaces', and the groups the prototypes'.
 **/
bool materialEmitter(const geometry::Prototypes & prototypes, const Shading & shading, std::uint32_t material, const std::vector<std::uint32_t> & placed,
    kernel::light::Light & out);

/**
 * The mesh light that makes each geometry of the scene emit, by the geometry's index in the
 * scene: the first, in the order of their indices, of those that name it.
 **/
std::map<std::uint32_t, scene::Handle> meshEmitters(const scene::Scene & scene);

/**
 * Everything the lights of the prototypes' geometries are made from, as bytes. That is each chain
 * of instances from the world whose geometry a mesh light names, or some of whose faces take a
 * material that emits or that encloses a medium. It holds the instances' transformations, the
 * place of each such material and what it emits, the slots of the geometry's faces where they take
 * more than one, and the geometry's points or dimensions. What a shaded light's material emits is
 * its program's instructions and values, the description of its group, and the geometry's primvars,
 * which either may read. A chain that makes lightless lights alone gives what they emit and its
 * instances, and not where it stands. Two prototypes give the same bytes when they give their
 * geometries the same lights. Their volumes are left out. The materials are the shading's
 * surfaces'.
 **/
std::vector<std::uint8_t> emitting(const geometry::Prototypes & prototypes, const std::map<std::uint32_t, scene::Handle> & named, const Shading & shading);

};  // namespace v3d::moya::light::internal
