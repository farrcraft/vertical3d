/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::kernel::integrate {

/**
 * The depth limits until the options set them: Cycles'. The volume's is the diffuse one's, since
 * Cycles' of zero lets a path scatter once in a medium, and moya's counts that scattering.
 **/
inline constexpr std::uint32_t kMaxDepth = 12;
inline constexpr std::uint32_t kKindDepth = 4;
inline constexpr std::uint32_t kRouletteDepth = 3;

/** The most events a walk below a surface makes until the options set it: Cycles'. **/
inline constexpr std::uint32_t kSubsurfaceDepth = 256;

/**
 * The most refracting interfaces a manifold walk crosses, and the most steps it takes, until the
 * options set them. The steps are Cycles'.
 **/
inline constexpr std::uint32_t kMneeInterfaces = 4;
inline constexpr std::uint32_t kMneeIterations = 64;

/**
 * How a path finds the lights with a shape: by multiple importance sampling of a light and the
 * BSDF at each bounce, by sampling a light alone, or by the BSDF alone.
 **/
enum class Strategy : std::uint8_t {
    Mis,
    Light,
    Bsdf
};

/**
 * How a light sample draws its light: by the light tree, by what each light may bring to the
 * shading point, or in proportion to each light's power alone.
 **/
enum class Picking : std::uint8_t {
    Tree,
    Power
};

/**
 * What the scene's options set for the integrator. A path ends after maxDepth bounces in all, or
 * when a bounce of one kind would take that kind past its own limit. A scattering event in a
 * medium is a bounce of its own kind, which volumeDepth limits. From rouletteDepth bounces
 * on, Russian roulette may end it. A walk below a surface counts its events against
 * subsurfaceDepth alone, and none of them against any other limit. The strategy says how it
 * finds the lights, and picking how a light sample draws one.
 *
 * mnee is one when manifold next event estimation finds the caustics marked casters refract. A
 * walk crosses at most mneeInterfaces interfaces, and takes at most mneeIterations steps.
 **/
struct Settings {
    std::uint32_t maxDepth { kMaxDepth };
    std::uint32_t diffuseDepth { kKindDepth };
    std::uint32_t glossyDepth { kKindDepth };
    std::uint32_t specularDepth { kMaxDepth };
    std::uint32_t transmissionDepth { kMaxDepth };
    std::uint32_t volumeDepth { kKindDepth };
    std::uint32_t subsurfaceDepth { kSubsurfaceDepth };
    std::uint32_t rouletteDepth { kRouletteDepth };
    Strategy strategy { Strategy::Mis };
    Picking picking { Picking::Tree };
    std::uint32_t mnee { 0 };
    std::uint32_t mneeInterfaces { kMneeInterfaces };
    std::uint32_t mneeIterations { kMneeIterations };
};

};  // namespace v3d::moya::kernel::integrate
