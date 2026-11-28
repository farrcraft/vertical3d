/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/integrate/media/Collisions.h>
#include <moya/libmoya/kernel/integrate/media/Crossings.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/texture/Texels.h>
#include <moya/libmoya/kernel/volume/Homogeneous.h>
#include <moya/libmoya/kernel/volume/Volumes.h>

#include <cmath>
#include <cstdint>
#include <limits>

#include <glm/vec2.hpp>

namespace v3d::moya::kernel::integrate::media {

/**
 * A ray's flight through media against a majorant, from one collision to the next. The majorant
 * is a homogeneous medium's extinction around the volumes, and the sum of each volume's bound
 * over the cell of it the ray is in. A distance is drawn from the majorant at the tracked
 * wavelength, and drawn again wherever the majorant changes: where the ray enters a volume or
 * leaves a cell. A majorant of none there draws nothing, and the ray flies on to the change.
 *
 * - **t** is the ray's parameter, from its start to end, and length the length of its direction.
 * - **around** is the homogeneous medium's extinction, which is none in the air.
 * - **After each flight**, bound is the volumes' majorant where the ray now is, and majorant
 *   that with around. passed is the majorant's transmittance since the last collision, and
 *   passedVolumes the volumes' alone. u is the pair of numbers the collision was drawn by.
 * - **A flight ends** at a collision, at the ray's end, or after kMostCollisions steps, counted
 *   over every flight. reached says whether it ended at the ray's end.
 **/
struct Flight {
    float t { 0.0F };
    float end { 0.0F };
    float length { 1.0F };
    int tracked { 0 };
    spectrum::SampledSpectrum around { 0.0F };
    spectrum::SampledSpectrum bound { 0.0F };
    spectrum::SampledSpectrum majorant { 0.0F };
    spectrum::SampledSpectrum passed { 1.0F };
    spectrum::SampledSpectrum passedVolumes { 1.0F };
    glm::vec2 u { 0.0F };
    std::uint32_t steps { 0 };
    bool reached { false };

    /**
     * Flies on to the next collision, and whether there was one. Each collision's pair of numbers
     * comes from draw, called once for each distance drawn. The crossings are brought up to each
     * place the majorant changes, as advanceTo() says.
     **/
    template <texture::Texels X, typename Draw>
    MOYA_KERNEL bool fly(const surface::Surfaces & surfaces, const X & textures, const volume::Volumes & volumes, const spectrum::RgbTable & table, Crossings & crossings,
        const spectrum::SampledWavelengths & wavelengths, float time, const Draw & draw) {
        passed = spectrum::SampledSpectrum(1.0F);
        passedVolumes = spectrum::SampledSpectrum(1.0F);
        reached = false;
        const bool alone = around.black();
        for (; steps < kMostCollisions; ++steps) {
            const float next = std::fmin(advanceTo(surfaces, textures, volumes, table, crossings, t, wavelengths, time, bound), end);
            majorant = alone ? bound : around + bound;
            float flight = std::numeric_limits<float>::infinity();
            u = glm::vec2 { 0.0F };
            if (majorant[tracked] > 0.0F) {
                u = draw();
                flight = volume::freeFlight(majorant[tracked], u.x) / length;
            }
            const bool collides = t + flight < next;
            const float span = (collides ? flight : next - t) * length;
            passed *= volume::transmittance(majorant, span);
            passedVolumes = alone ? passed : passedVolumes * volume::transmittance(bound, span);
            if (collides) {
                t += flight;
                ++steps;
                return true;
            }
            t = next;
            if (!(t < end)) {
                reached = true;
                return false;
            }
        }
        return false;
    }
};

};  // namespace v3d::moya::kernel::integrate::media
