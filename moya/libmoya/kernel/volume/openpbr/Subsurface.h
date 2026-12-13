/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/volume/Lobe.h>
#include <moya/libmoya/kernel/volume/Medium.h>

#include <cmath>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::volume::openpbr {

/** The least mean free path a subsurface is taken at, so its extinction stays finite. **/
inline constexpr float kLeastFreePath = 1.0e-6F;

/**
 * The single-scattering albedo of a medium seen as a colour, by the mapping OpenPBR gives. It is
 * one less s squared, over one less the anisotropy times s squared. s is 4.09712 plus 4.20863
 * times the colour, less the root of 9.59217 plus 41.6808 times the colour plus 17.7126 times its
 * square. The colour and the albedo are held to [0, 1], and the anisotropy to [-1, 1].
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the colour, then the anisotropy
MOYA_KERNEL inline float singleAlbedo(float colour, float anisotropy) {
    const float held = std::fmin(std::fmax(colour, 0.0F), 1.0F);
    const float s = 4.09712F + (4.20863F * held) - std::sqrt(9.59217F + (41.6808F * held) + (17.7126F * held * held));  // NOLINT(readability-magic-numbers) - OpenPBR's fit
    const float squared = s * s;
    const float forwards = std::fmin(std::fmax(anisotropy, -1.0F), 1.0F);
    return std::fmin(std::fmax((1.0F - squared) / (1.0F - (forwards * squared)), 0.0F), 1.0F);
}

/**
 * The medium below a subsurface of a colour, a mean free path in each ACEScg channel and an
 * anisotropy, which a path walks between entering and leaving the surface. Its extinction is one
 * over the mean free path, which is held to at least kLeastFreePath. Its scattering is the
 * extinction times the single-scattering albedo singleAlbedo() gives the colour, and its
 * absorption the rest. The one lobe scatters by the anisotropy.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the colour, then the mean free path
MOYA_KERNEL inline Medium walkedOf(const glm::vec3 & colour, const glm::vec3 & path, float anisotropy) {
    Medium out;
    const glm::vec3 extinct = glm::vec3(1.0F) / glm::max(path, glm::vec3(kLeastFreePath));
    const float forwards = glm::clamp(anisotropy, -1.0F, 1.0F);
    const glm::vec3 albedo { singleAlbedo(colour.x, forwards), singleAlbedo(colour.y, forwards), singleAlbedo(colour.z, forwards) };
    const glm::vec3 scattering = extinct * albedo;
    out.absorption = extinct - scattering;
    out.lobes[0] = Lobe { .scattering = scattering, .anisotropy = forwards };
    return out;
}

/**
 * The medium below an OpenPBR surface whose subsurface weight is above zero, which walkedOf()
 * gives its subsurface colour, a mean free path of its radius times its radius scale, and its
 * anisotropy. A negative radius is taken as zero. A surface of no subsurface weight, or a thin
 * wall, holds no such medium.
 **/
MOYA_KERNEL inline Medium walked(const surface::OpenPbr & surface) {
    if (surface.thinWalled != 0U || !(surface.subsurfaceWeight > 0.0F)) {
        return Medium {};
    }
    return walkedOf(surface.subsurfaceColour, glm::vec3(std::fmax(surface.subsurfaceRadius, 0.0F)) * surface.subsurfaceRadiusScale,
        surface.subsurfaceScatterAnisotropy);
}

};  // namespace v3d::moya::kernel::volume::openpbr
