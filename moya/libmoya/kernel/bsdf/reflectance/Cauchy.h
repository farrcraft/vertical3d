/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>

namespace v3d::moya::kernel::bsdf::reflectance {

/** Fraunhofer's d line, in nanometres, at which a dispersive dielectric's index is given. **/
inline constexpr float kLineD = 587.56F;

/** Fraunhofer's F line, in nanometres, the blue end of an Abbe number's span. **/
inline constexpr float kLineF = 486.13F;

/** Fraunhofer's C line, in nanometres, the red end of an Abbe number's span. **/
inline constexpr float kLineC = 656.27F;

/**
 * How a dielectric's index varies with the wavelength, by Cauchy's formula, n(λ) = A + B / λ²,
 * as OpenPBR defines its dispersion. The index at the d line is the dielectric's own, and the
 * Abbe number V, (n_d - 1) / (n_F - n_C), fixes B. OpenPBR's V is its Abbe number over its
 * dispersion scale.
 *
 * term is B over n_d, in square nanometres, so an index at a wavelength is the index at the d
 * line times factor(). That holds for an index relative to any medium that does not disperse. A
 * term of zero is no dispersion.
 **/
struct Cauchy {
    float term { 0.0F };

    /**
     * The dispersion of a dielectric of an index at the d line, by OpenPBR's scale and Abbe
     * number. A scale or an Abbe number of zero or less is none.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, the scale, then the number
    MOYA_KERNEL static Cauchy of(float index, float scale, float abbe) {
        Cauchy out;
        if (!(scale > 0.0F) || !(abbe > 0.0F) || !(index > 0.0F)) {
            return out;
        }
        const float span = (1.0F / (kLineF * kLineF)) - (1.0F / (kLineC * kLineC));
        out.term = (index - 1.0F) * scale / (index * abbe * span);
        return out;
    }

    /** Whether the index varies with the wavelength at all. **/
    MOYA_KERNEL bool present() const {
        return term != 0.0F;
    }

    /** The index at a wavelength in nanometres over the index at the d line. **/
    MOYA_KERNEL float factor(float lambda) const {
        return 1.0F + (term * ((1.0F / (lambda * lambda)) - (1.0F / (kLineD * kLineD))));
    }
};

};  // namespace v3d::moya::kernel::bsdf::reflectance
