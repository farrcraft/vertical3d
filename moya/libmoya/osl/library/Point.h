/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/osl/Point.h>

#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * The ray types a shader's raytype() names, in the order of their bits: the first is bit 0, the
 * second bit 1, and so on. They are the names Cycles gives its ray types.
 **/
inline constexpr const char * const kRayTypes[] = { "camera", "reflection", "refraction", "diffuse", "glossy", "singular", "transparent", "shadow", "volume_scatter" };

/** The bit of each ray type, as raytype() gives it for the name of the same place in kRayTypes. **/
inline constexpr std::uint32_t kCameraRay = kernel::osl::kCameraRay;
inline constexpr std::uint32_t kReflectionRay = kernel::osl::kReflectionRay;
inline constexpr std::uint32_t kRefractionRay = kernel::osl::kRefractionRay;
inline constexpr std::uint32_t kDiffuseRay = kernel::osl::kDiffuseRay;
inline constexpr std::uint32_t kGlossyRay = kernel::osl::kGlossyRay;
inline constexpr std::uint32_t kSingularRay = kernel::osl::kSingularRay;
inline constexpr std::uint32_t kTransparentRay = kernel::osl::kTransparentRay;
inline constexpr std::uint32_t kShadowRay = kernel::osl::kShadowRay;
inline constexpr std::uint32_t kVolumeScatterRay = kernel::osl::kVolumeScatterRay;

/** An instance, geometry or primitive a point does not have. **/
inline constexpr std::uint32_t kNone = kernel::osl::kNone;

/** A shading point as moya_osl reads it, which OSL's shader globals are made from. **/
using Point = kernel::osl::Point;

};  // namespace v3d::moya::osl::library
