/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/program/Run.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/sample/Hash.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>

#include <cmath>
#include <cstdint>

#include <glm/common.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::moya::kernel::integrate::opacity {

/** How far a hash is shifted down to leave the 24 bits a float in [0, 1) holds. **/
inline constexpr std::uint32_t kHashToFloat = 40;

/** One over two to the 24th, which turns 24 bits into a float in [0, 1). **/
inline constexpr float kFloatStep = 1.0F / 16777216.0F;

/** Two to the 24th, which turns a draw in [0, 1) into 24 bits. **/
inline constexpr float kFloatSteps = 16777216.0F;

/** What a number hashed for a hit decides. Two choices at one hit take numbers of their own. **/
enum class Choice : std::uint8_t {
    /** Whether a ray is stopped by a surface that is cut out. **/
    Kept,

    /** Whether a path goes on past a blended surface that stopped its ray. **/
    Passed
};

/** How far a choice is shifted up, past the bits of a draw. **/
inline constexpr std::uint32_t kChoiceShift = 24;

/** An opacity held to [0, 1]. **/
MOYA_KERNEL inline float heldOpacity(float opacity) {
    return std::fmin(1.0F, std::fmax(0.0F, opacity));
}

/**
 * The opacity of the surface a ray met, from zero where it is cut away to one. A face with no
 * material, or whose material is not cut out, is opaque, and a boundary is clear. A traversal asks
 * about every face of a geometry when any of them is cut out, so an opaque one is told by its
 * material alone, before anything is shaded. A cut-out material's program gives
 * it at the hit where it varies, reading its images at their finest level: a layered material's
 * as its OpenPBR opacity, and a flattened one's at its treeOpacity register. Otherwise the opacity
 * the material holds gives it.
 **/
template <texture::Texels X>
MOYA_KERNEL float opacityAt(const surface::Surfaces & surfaces, const X & textures, const geometry::Hit & hit, const geometry::Ray & ray) {
    const std::uint32_t named = surfaces.materialOf(hit);
    if (named == surface::kNoMaterial) {
        return 1.0F;
    }
    const surface::Material & material = surfaces.materials[named];
    if (material.boundary != 0U) {
        return 0.0F;
    }
    if (!material.cutOut()) {
        return 1.0F;
    }
    if (material.programmedOpacity == 0U) {
        return heldOpacity(material.surface.geometryOpacity);
    }
    const surface::ShadingPoint point = surfaces.at(hit, ray);
    float opacity = material.surface.geometryOpacity;
    if (material.flattened != 0U && material.treeOpacity < program::kRegisters) {
        float registers[program::kRegisters] {};
        program::run(surfaces, textures, point, material.program, registers);
        opacity = registers[material.treeOpacity];
    } else {
        opacity = program::evaluate(surfaces, textures, point, material.program).geometryOpacity;
    }
    return heldOpacity(opacity);
}

/**
 * Whether a hit lies on a triangle, for hashed(), whose placed is true for every other primitive.
 **/
MOYA_KERNEL inline bool onTriangle(const surface::Surfaces & surfaces, const geometry::Hit & hit) {
    glm::mat4 toWorld { 1.0F };
    std::uint32_t placed = surface::kGroup;
    std::uint32_t naming = surface::kNoInstance;
    const bool held = surfaces.chainAt(hit.instances, hit.depth, hit.time, toWorld, placed, naming);
    return held && surfaces.geometries[placed].form == geometry::primitive::Form::Triangles;
}

/**
 * A number in [0, 1) for a hit. It is hashed from a draw of the sample and the primitive the hit
 * met. It is hashed too from the place among the world's instances of each instance of the chain
 * that placed it, and from the place on the primitive when placed is true. Two surfaces along one
 * ray take numbers apart from each other, and a place met twice takes the same one.
 *
 * An instance's place counts only the instances before it, so the number does not depend on how
 * many other objects the scene made first, such as its channels and outputs. Two clients that
 * make the same instances in the same order give the same numbers.
 *
 * The place tells the near and the far side of one primitive apart. A triangle is met once by a
 * ray, so its place is left out. A GPU's hardware tests a triangle and rounds its place apart from
 * the CPU's test, and the number would differ between the devices. Every other primitive is tested
 * by the same code on every device, and its place is the same on each.
 **/
MOYA_KERNEL inline float hashed(float draw, const geometry::Hit & hit, bool placed, const surface::Surfaces & surfaces, Choice choice = Choice::Kept) {
    const std::uint64_t bits = static_cast<std::uint64_t>(draw * kFloatSteps) | (static_cast<std::uint64_t>(choice) << kChoiceShift);
    std::uint64_t value = sample::mix(bits ^ (static_cast<std::uint64_t>(hit.primitive) << 32U));
    if (placed) {
        value = sample::mix(value ^ ((static_cast<std::uint64_t>(glm::floatBitsToUint(hit.uv.x)) << 32U) | glm::floatBitsToUint(hit.uv.y)));
    }
    for (std::uint32_t level = 0; level < hit.depth && level < geometry::kInstanceDepth; ++level) {
        value = sample::mix(value ^ surfaces.placeOf(hit.instances[level]));
    }
    return static_cast<float>(value >> kHashToFloat) * kFloatStep;
}

};  // namespace v3d::moya::kernel::integrate::opacity
