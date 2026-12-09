/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/bsdf/scattering/Compensation.h>
#include <moya/libmoya/kernel/bsdf/reflectance/F82.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Fresnel.h>
#include <moya/libmoya/kernel/bsdf/scattering/Fuzz.h>
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/scattering/Schlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Specular.h>
#include <moya/libmoya/kernel/bsdf/reflectance/ThinFilm.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/surface/Normal.h>

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/** How close two frames' normals and tangents lie, by their dot products, to be one frame. **/
inline constexpr float kSameFrame = 0.9999F;

/**
 * How a tree of closures flattened as Nodes.h lays it out becomes a BSDF's closures, for light
 * leaving along outgoing.
 *
 * - **Each closure node becomes one closure**, weighted by its node's weight times the scale of
 *   the group it lies in. The root's scale is one.
 * - **A layer scales its base by one less its top's albedo.** Its top's scale is its group's
 *   times its weight, and its base's that times one less the top's albedo at each wavelength,
 *   held to [0, 1]. A group's albedo is the sum over its nodes of each weight times what the node
 *   covers. A closure covers its albedo at outgoing's cosine, as a white one reflects it, and a
 *   layer covers its top's albedo plus its base's times one less its top's.
 * - **A diffuse, Oren-Nayar, Burley, translucent or mirror closure covers all**, as a white one
 *   reflects or passes all of it. Sheen covers fuzz's albedo, a specular reflection and a
 *   dielectric their reflection's albedo, and a conductor and a Schlick reflection the albedo of
 *   their Fresnel factor, compensation and all.
 * - **A BSDF holds two frames**, so closures that name more than two normals share them. The first
 *   closure's normal and tangent make the shading frame, and the first that names another makes
 *   the coat frame. A closure of a third takes the frame whose normal lies nearer its own. Each is
 *   made as surface::frameAbout() makes one, from the tangent frame given. An isotropic closure
 *   reads no tangent, so it names another frame only by its normal.
 * - **Each colour becomes a reflectance through the table**, and each weight an unbounded
 *   spectrum. A conductor's complex index becomes OpenPBR's F82 factor: its reflectance at normal
 *   incidence, and the tint that meets its exact Fresnel factor at the tint's cosine. An index is
 *   taken relative to the medium outside, which the BSDF holds.
 *
 * A node of an unknown kind, or of a group past the most, adds nothing.
 **/
struct Flattened {
    /**
     * Adds the closures of a flattened tree to a BSDF whose albedo tables, geometric normal and
     * outside index are set.
     *
     * @param flat the tree, of kFlattenedFloats floats
     * @param tangents the tangent frame the surfaces give the point
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the tree, the table, then the frame
    MOYA_KERNEL static void add(Bsdf & out, const float * flat, const spectrum::RgbTable & table, const spectrum::SampledWavelengths & wavelengths,
        const surface::Frame & tangents, const glm::vec3 & outgoing) {
        out.wavelengths = wavelengths;
        const float counted = flat[0];
        const float most = std::fmin(counted, static_cast<float>(kMostNodes));
        const std::uint32_t count = counted > 0.0F ? static_cast<std::uint32_t>(most) : 0U;  // checked: above zero, and at most kMostNodes
        Closure made[kMostNodes];
        spectrum::SampledSpectrum covered[kMostNodes];
        Frames frames;
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            const Node kind = kindOf(node);
            if (kind == Node::Layer || static_cast<std::uint32_t>(kind) >= kNodeKinds) {
                continue;
            }
            made[i] = closureOf(kind, node, table, wavelengths, out.outside);
            frames.place(out, made[i], tangents, vectorAt(node, kNodeNormal), vectorAt(node, kNodeTangent), outgoing);
            const surface::Frame & own = made[i].coated ? out.coatFrame : out.frame;
            covered[i] = covers(made[i], out.albedos, std::fabs(glm::dot(outgoing, own.normal)));
        }
        spectrum::SampledSpectrum albedo[kMostGroups];
        for (std::uint32_t i = count; i > 0U; --i) {
            const float * node = nodeAt(flat, i - 1U);
            const std::uint32_t group = groupOf(node, kNodeGroup);
            const Node kind = kindOf(node);
            if (group >= kMostGroups || static_cast<std::uint32_t>(kind) >= kNodeKinds) {
                continue;
            }
            const spectrum::SampledSpectrum weight = spectrum::unbounded(table, vectorAt(node, kNodeWeight), wavelengths);
            if (kind != Node::Layer) {
                albedo[group] += weight * covered[i - 1U];
                continue;
            }
            const std::uint32_t top = groupOf(node, kNodeTop);
            if (top + 1U < kMostGroups) {
                const spectrum::SampledSpectrum over = held(albedo[top]);
                albedo[group] += weight * (over + ((spectrum::SampledSpectrum(1.0F) - over) * albedo[top + 1U]));
            }
        }
        spectrum::SampledSpectrum scale[kMostGroups];
        scale[0] = spectrum::SampledSpectrum(1.0F);
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            const std::uint32_t group = groupOf(node, kNodeGroup);
            const Node kind = kindOf(node);
            if (group >= kMostGroups || static_cast<std::uint32_t>(kind) >= kNodeKinds) {
                continue;
            }
            const spectrum::SampledSpectrum weighed = scale[group] * spectrum::unbounded(table, vectorAt(node, kNodeWeight), wavelengths);
            if (kind != Node::Layer) {
                made[i].weight = made[i].weight * weighed;
                out.add(made[i]);
                continue;
            }
            const std::uint32_t top = groupOf(node, kNodeTop);
            if (top + 1U < kMostGroups) {
                scale[top] = weighed;
                scale[top + 1U] = weighed * (spectrum::SampledSpectrum(1.0F) - held(albedo[top]));
            }
        }
    }

    /**
     * The albedo a closure covers what lies below it with, at each wavelength, at outgoing's
     * cosine to its frame's normal, as a white one reflects it.
     **/
    MOYA_KERNEL static spectrum::SampledSpectrum covers(const Closure & closure, const Albedos & albedos, float cosine) {
        const float alpha = scattering::Compensation::alphaOf(closure.alpha);
        switch (closure.model) {
            case Model::Fuzz:
                return spectrum::SampledSpectrum(scattering::Fuzz::albedo(cosine, closure.roughness));
            case Model::Specular:
            case Model::Dielectric:
                return spectrum::SampledSpectrum(scattering::Specular::albedo(albedos, cosine, alpha, std::fmax(closure.ior, 1.0F / closure.ior)));
            case Model::Conductor:
                return glossy(albedos, cosine, alpha, closure.fresnel(cosine), closure.fresnel.average());
            case Model::Schlick:
                return scattering::Schlick::albedo(albedos, cosine, alpha, closure.schlick);
            case Model::Diffuse:
            case Model::Mirror:
            case Model::OrenNayar:
            case Model::Hair:
            case Model::Burley:
                break;
        }
        return spectrum::SampledSpectrum(1.0F);
    }

 private:
    /**
     * The two frames of a BSDF as closures claim them: the shading frame by the first, and the
     * coat frame by the first that names another.
     **/
    struct Frames {
        bool shading { false };
        bool coat { false };

        /** Puts a closure in its frame, claiming one when it names a frame not yet claimed. **/
        // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the normal, the tangent, outgoing
        MOYA_KERNEL void place(Bsdf & out, Closure & closure, const surface::Frame & tangents, const glm::vec3 & normal, const glm::vec3 & tangent,
            const glm::vec3 & outgoing) {
            const surface::Frame named = surface::frameAbout(tangents, normal, tangent, out.geometric, outgoing);
            // an isotropic closure reads no tangent, so any frame of its normal is its own
            const bool isotropic = !(closure.alpha.x != closure.alpha.y);
            if (!shading) {
                out.frame = named;
                out.coatFrame = named;
                shading = true;
                return;
            }
            if (same(named, out.frame, isotropic)) {
                return;
            }
            if (!coat) {
                out.coatFrame = named;
                coat = true;
                closure.coated = true;
                return;
            }
            closure.coated = same(named, out.coatFrame, isotropic) || glm::dot(named.normal, out.coatFrame.normal) > glm::dot(named.normal, out.frame.normal);
        }

        /** Whether two frames are one: their normals alike, and their tangents unless unread. **/
        MOYA_KERNEL static bool same(const surface::Frame & one, const surface::Frame & other, bool isotropic) {
            return glm::dot(one.normal, other.normal) > kSameFrame && (isotropic || glm::dot(one.tangent, other.tangent) > kSameFrame);
        }
    };

    /** The node of a flattened tree at an index. **/
    MOYA_KERNEL static const float * nodeAt(const float * flat, std::uint32_t index) {
        return flat + 1U + (static_cast<std::size_t>(index) * kNodeFloats);
    }

    /** Three floats of a node from a first. **/
    MOYA_KERNEL static glm::vec3 vectorAt(const float * node, std::uint32_t first) {
        return glm::vec3 { node[first], node[first + 1U], node[first + 2U] };
    }

    /** A node's kind, or one past the last for a float that names none. **/
    MOYA_KERNEL static Node kindOf(const float * node) {
        const float kind = node[kNodeKind];
        return kind >= 0.0F && kind < static_cast<float>(kNodeKinds) ? static_cast<Node>(static_cast<std::uint32_t>(kind)) : static_cast<Node>(kNodeKinds);
    }

    /** A group a node's float names, or one past the most for a float that names none. **/
    MOYA_KERNEL static std::uint32_t groupOf(const float * node, std::uint32_t at) {
        const float group = node[at];
        return group >= 0.0F && group < static_cast<float>(kMostGroups) ? static_cast<std::uint32_t>(group) : kMostGroups;
    }

    /** A spectrum held to [0, 1] at each wavelength. **/
    MOYA_KERNEL static spectrum::SampledSpectrum held(const spectrum::SampledSpectrum & given) {
        spectrum::SampledSpectrum out;
        for (int i = 0; i < spectrum::kSamples; ++i) {
            out[i] = std::fmin(std::fmax(given[i], 0.0F), 1.0F);
        }
        return out;
    }

    /** An index relative to the medium outside, or its reciprocal below one. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, then the outside's
    MOYA_KERNEL static float relative(float ior, float outside) {
        const float out = ior / outside;
        return out < 1.0F ? 1.0F / out : out;
    }

    /**
     * The albedo of a microfacet reflection of a Fresnel factor at outgoing's cosine and of its
     * mean: the table's albedo times the factor, and what the compensation gives back.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cosine, then the alpha
    MOYA_KERNEL static spectrum::SampledSpectrum glossy(const Albedos & albedos, float cosine, float alpha, const spectrum::SampledSpectrum & fresnel,
        const spectrum::SampledSpectrum & average) {
        const float once = albedos.at(cosine, alpha);
        const float mean = albedos.averageAt(alpha);
        spectrum::SampledSpectrum out;
        for (int i = 0; i < spectrum::kSamples; ++i) {
            out[i] = (fresnel[i] * once) + (mean < 1.0F ? (1.0F - once) * scattering::Compensation::bounced(average[i], mean) : 0.0F);
        }
        return out;
    }

    /**
     * OpenPBR's F82 factor of a complex index, at each wavelength: the reflectance at normal
     * incidence, and the tint that brings Schlick's factor to the exact one at the tint's cosine.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index's two parts
    MOYA_KERNEL static reflectance::F82 conductorOf(const glm::vec3 & index, const glm::vec3 & extinction, const spectrum::RgbTable & table,
        const spectrum::SampledWavelengths & wavelengths) {
        glm::vec3 normal { 0.0F };
        glm::vec3 tint { 1.0F };
        for (int i = 0; i < 3; ++i) {
            normal[i] = reflectance::Fresnel::conductor(1.0F, index[i], extinction[i]);
            const float schlick = reflectance::F82::schlick(normal[i], reflectance::kTintCosine);
            tint[i] = schlick > 0.0F ? reflectance::Fresnel::conductor(reflectance::kTintCosine, index[i], extinction[i]) / schlick : 1.0F;
        }
        return reflectance::F82 { .normal = spectrum::reflectance(table, normal, wavelengths), .tint = spectrum::reflectance(table, tint, wavelengths) };
    }

    /** A thin film a node names, its index relative to the medium outside. **/
    MOYA_KERNEL static reflectance::ThinFilm filmOf(const float * node, float outside) {
        return reflectance::ThinFilm { .thickness = std::fmax(node[kNodeFilm], 0.0F), .ior = relative(std::fmax(node[kNodeFilm + 1U], 1.0F), outside) };
    }

    /** The closure a node of a kind makes, its weight before the node's weight and its group's. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the kind, then the node
    MOYA_KERNEL static Closure closureOf(Node kind, const float * node, const spectrum::RgbTable & table, const spectrum::SampledWavelengths & wavelengths,
        float outside) {
        Closure out;
        out.weight = spectrum::SampledSpectrum(1.0F);
        const spectrum::SampledSpectrum first = spectrum::reflectance(table, vectorAt(node, kNodeFirst), wavelengths);
        const glm::vec2 alpha { std::fmax(node[kNodeRoughness], scattering::kLeast), std::fmax(node[kNodeRoughness + 1U], scattering::kLeast) };
        const float roughness = std::fmin(std::fmax(node[kNodeRoughness], 0.0F), 1.0F);
        switch (kind) {
            case Node::Diffuse:
            case Node::Translucent:
                out.model = Model::Diffuse;
                out.weight = first;
                out.through = kind == Node::Translucent;
                break;
            case Node::OrenNayar:
            case Node::Burley:
            case Node::Sheen:
                out.model = Model::Fuzz;
                if (kind != Node::Sheen) {
                    out.model = kind == Node::OrenNayar ? Model::OrenNayar : Model::Burley;
                }
                out.colour = first;
                out.roughness = roughness;
                break;
            case Node::Specular:
                out.model = Model::Specular;
                out.alpha = alpha;
                out.ior = relative(std::fmax(node[kNodeIor], 1.0F), outside);
                out.colour = first;
                out.film = filmOf(node, outside);
                out.filmWeight = out.film.present() ? 1.0F : 0.0F;
                break;
            case Node::Dielectric:
                out.model = Model::Dielectric;
                out.alpha = alpha;
                out.ior = std::fmax(node[kNodeIor], kLeastBend) / outside;
                out.colour = first;
                out.transmitted = spectrum::reflectance(table, vectorAt(node, kNodeSecond), wavelengths);
                break;
            case Node::Conductor:
                out.model = Model::Conductor;
                out.alpha = alpha;
                out.fresnel = conductorOf(vectorAt(node, kNodeFirst), vectorAt(node, kNodeSecond), table, wavelengths);
                out.film = filmOf(node, outside);
                out.filmWeight = out.film.present() ? 1.0F : 0.0F;
                break;
            case Node::Schlick:
                out.model = Model::Schlick;
                out.alpha = alpha;
                out.colour = first;
                out.schlick = reflectance::GeneralSchlick { .normal = spectrum::reflectance(table, vectorAt(node, kNodeSecond), wavelengths),
                    .grazing = spectrum::reflectance(table, vectorAt(node, kNodeThird), wavelengths),
                    .exponent = node[kNodeIor] };
                break;
            case Node::Mirror:
                out.model = Model::Mirror;
                break;
            case Node::Transparent:
                out.model = Model::Dielectric;
                out.ior = 1.0F;
                out.thin = true;
                out.alpha = glm::vec2 { 0.0F };
                break;
            case Node::Layer:
                break;
        }
        return out;
    }
};

};  // namespace v3d::moya::kernel::bsdf
