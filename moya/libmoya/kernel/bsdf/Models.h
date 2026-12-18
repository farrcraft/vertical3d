/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/scattering/Burley.h>
#include <moya/libmoya/kernel/bsdf/scattering/Conductor.h>
#include <moya/libmoya/kernel/bsdf/scattering/Dielectric.h>
#include <moya/libmoya/kernel/bsdf/scattering/Diffuse.h>
#include <moya/libmoya/kernel/bsdf/scattering/Fuzz.h>
#include <moya/libmoya/kernel/bsdf/scattering/Hair.h>
#include <moya/libmoya/kernel/bsdf/scattering/Mirror.h>
#include <moya/libmoya/kernel/bsdf/scattering/OrenNayar.h>
#include <moya/libmoya/kernel/bsdf/scattering/Schlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Shared.h>
#include <moya/libmoya/kernel/bsdf/scattering/Specular.h>
#include <moya/libmoya/kernel/bsdf/Singular.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/**
 * A model that spreads light over directions. It gives its value and its density for two
 * directions in its closure's frame, draws a direction, and names the kind of bounce between two.
 * A closure of such a model that is too smooth to spread is singular, and scatters instead.
 **/
template <typename M>
concept Spreads = requires(const Closure & closure, const scattering::Shared & shared, const glm::vec3 & direction, const glm::vec2 & u, float choice) {
    M::evaluate(closure, shared, direction, direction);
    M::density(closure, shared, direction, direction);
    M::sample(closure, shared, direction, u, choice);
    M::lobe(closure, shared, direction, direction);
};

/** A model whose closure can be singular, which scatters outgoing into one direction or two. **/
template <typename M>
concept Scatters = requires(const Closure & closure, const scattering::Shared & shared, const glm::vec3 & direction, float choice) {
    M::scatter(closure, shared, direction, choice);
};

/**
 * Calls visit with the model a closure names, as a value of its type. A model is a type of static
 * functions that each take its closure and what the BSDF shares with every model. Each gives what
 * it reflects at each wavelength, and spreads light, scatters it, or both. Every operation of a
 * BSDF on its closures goes through this one switch over a model.
 **/
template <typename Visit>
MOYA_KERNEL auto modelled(Model model, const Visit & visit) {
    switch (model) {
        case Model::Diffuse:
            return visit(scattering::Diffuse {});
        case Model::Mirror:
            return visit(scattering::Mirror {});
        case Model::Conductor:
            return visit(scattering::Conductor {});
        case Model::Dielectric:
            return visit(scattering::Dielectric {});
        case Model::OrenNayar:
            return visit(scattering::OrenNayar {});
        case Model::Specular:
            return visit(scattering::Specular {});
        case Model::Fuzz:
            return visit(scattering::Fuzz {});
        case Model::Hair:
            return visit(scattering::Hair {});
        case Model::Burley:
            return visit(scattering::Burley {});
        case Model::Schlick:
            return visit(scattering::Schlick {});
    }
    return visit(scattering::Diffuse {});
}

};  // namespace v3d::moya::kernel::bsdf
