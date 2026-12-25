/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Albedos.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/bsdf/Closure.h>
#include <moya/libmoya/kernel/bsdf/Layering.h>
#include <moya/libmoya/kernel/bsdf/Model.h>
#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/bsdf/scattering/Compensation.h>
#include <moya/libmoya/kernel/bsdf/reflectance/F82.h>
#include <moya/libmoya/kernel/bsdf/reflectance/Fresnel.h>
#include <moya/libmoya/kernel/bsdf/scattering/Fuzz.h>
#include <moya/libmoya/kernel/bsdf/reflectance/GeneralSchlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Ggx.h>
#include <moya/libmoya/kernel/bsdf/scattering/Hair.h>
#include <moya/libmoya/kernel/bsdf/scattering/Schlick.h>
#include <moya/libmoya/kernel/bsdf/scattering/Specular.h>
#include <moya/libmoya/kernel/bsdf/reflectance/ThinFilm.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Rgb.h>
#include <moya/libmoya/kernel/spectrum/RgbTable.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/Frame.h>
#include <moya/libmoya/kernel/surface/Hair.h>
#include <moya/libmoya/kernel/surface/Normal.h>
#include <moya/libmoya/kernel/volume/Enclosed.h>
#include <moya/libmoya/kernel/volume/Medium.h>
#include <moya/libmoya/kernel/volume/openpbr/Subsurface.h>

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
 *   the group it lies in, with its node's label. The root's scale is one.
 * - **A layer scales its base by one less its top's albedo.** Its top's scale is its group's
 *   times its weight, and its base's that times one less the top's albedo at each wavelength,
 *   held to [0, 1]. A group's albedo is the sum over its nodes of each weight times what the node
 *   covers. A closure covers its albedo at outgoing's cosine, as a white one reflects it, and a
 *   layer covers its top's albedo plus its base's times one less its top's.
 * - **A diffuse, Oren-Nayar, Burley, translucent, mirror or hair closure covers all**, as a white
 *   one reflects or passes all of it. Sheen covers fuzz's albedo, a specular reflection and a
 *   dielectric their reflection's albedo, and a conductor and a Schlick reflection the albedo of
 *   their Fresnel factor, compensation and all.
 * - **A BSDF holds two frames**, so closures that name more than two normals share them. The first
 *   closure's normal and tangent make the shading frame, and the first that names another makes
 *   the coat frame. A closure of a third takes the frame whose normal lies nearer its own. Each is
 *   made as surface::frameAbout() makes one, from the tangent frame given. An isotropic closure
 *   reads no tangent, so it names another frame only by its normal. A hair names the frame its
 *   fibre runs along.
 * - **A BSDF holds one fibre**, so the first hair node makes it, and every hair node after the
 *   first adds nothing.
 * - **A holdout makes no closure.** Its weight, times its group's scale, adds to the BSDF's
 *   holdout, and it covers nothing.
 * - **An emission makes no closure.** Its weight times its first colour, as an illuminant, times
 *   its group's scale, adds to the BSDF's emission, and it covers nothing.
 * - **A medium makes no closure** and covers nothing. enclosed() gives the medium of a tree's
 *   medium nodes.
 * - **A subsurface makes a white diffuse closure through the surface, which walks.** A path it
 *   carries into the surface walks the medium walked() gives, and meets the surface from inside as
 *   walk() gives it. The denoiser sees the subsurface's colour. On a thin wall it is a diffuse
 *   reflection of its colour, which does not walk. It covers all, as a diffuse closure does.
 * - **Each colour becomes a reflectance through the table**, and each weight an unbounded
 *   spectrum. A conductor's complex index becomes OpenPBR's F82 factor: its reflectance at normal
 *   incidence, and the tint that meets its exact Fresnel factor at the tint's cosine. An index is
 *   taken relative to the medium outside, which the BSDF holds.
 *
 * A node of an unknown kind, of a group past the most, or past the floats a tree is given adds
 * nothing.
 **/
struct Flattened {
    /**
     * Where a tree is added: the tangent frame the surfaces give the point, the frame a hair's
     * fibre runs along with its tangent, the offset across its width the fibre is met at, as
     * scattering::Hair::fibre() takes it, and the direction light leaves along. On a thin wall
     * every dielectric is thin, so light leaves it on the far side unbent.
     **/
    struct Place {
        surface::Frame tangents;
        surface::Frame fibre;
        float offset { 0.0F };
        glm::vec3 outgoing { 0.0F, 0.0F, 1.0F };
        bool thin { false };
    };

    /**
     * Adds the closures of a flattened tree to a BSDF whose albedo tables, geometric normal and
     * outside index are set, a hair's fibre running along the tangent frame at the middle of its
     * width.
     *
     * @param flat the tree, of kFlattenedFloats floats
     * @param tangents the tangent frame the surfaces give the point
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the tree, the table, then the frame
    MOYA_KERNEL static void add(Bsdf & out, const float * flat, const spectrum::RgbTable & table, const spectrum::SampledWavelengths & wavelengths,
        const surface::Frame & tangents, const glm::vec3 & outgoing) {
        add(out, flat, kFlattenedFloats, table, wavelengths, Place { .tangents = tangents, .fibre = tangents, .offset = 0.0F, .outgoing = outgoing });
    }

    /**
     * Adds the closures of a flattened tree of some floats to a BSDF whose albedo tables,
     * geometric normal and outside index are set.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the tree, its floats, then the table
    MOYA_KERNEL static void add(Bsdf & out, const float * flat, std::uint32_t floats, const spectrum::RgbTable & table,
        const spectrum::SampledWavelengths & wavelengths, const Place & place) {
        out.wavelengths = wavelengths;
        const std::uint32_t count = countOf(flat, floats);
        Closure made[kMostNodes];
        Node kinds[kMostNodes] {};
        spectrum::SampledSpectrum covered[kMostNodes];
        Frames frames;
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            kinds[i] = kindOf(node);
            if (!placed(out, frames, node, kinds[i], made[i], table, place)) {
                continue;
            }
            made[i].label = labelOf(node);
            const surface::Frame & own = made[i].coated ? out.coatFrame : out.frame;
            covered[i] = covers(made[i], out.albedos, out.wavelengths, std::fabs(glm::dot(place.outgoing, own.normal)));
        }
        spectrum::SampledSpectrum albedo[kMostGroups];
        for (std::uint32_t i = count; i > 0U; --i) {
            const float * node = nodeAt(flat, i - 1U);
            const std::uint32_t group = groupOf(node, kNodeGroup);
            const Node kind = kinds[i - 1U];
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
            const Node kind = kinds[i];
            if (group >= kMostGroups || static_cast<std::uint32_t>(kind) >= kNodeKinds) {
                continue;
            }
            const spectrum::SampledSpectrum weighed = scale[group] * spectrum::unbounded(table, vectorAt(node, kNodeWeight), wavelengths);
            if (scatterless(out, node, kind, scale[group], weighed, table, wavelengths)) {
                continue;
            }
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
     * Adds a node that scatters nothing to the BSDF, and gives whether it is one. A holdout adds
     * its weight, times its group's scale, to the holdout, and an emission its weight times its
     * colour, as an illuminant, times the scale, to the emission. A medium adds nothing here.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scale, then the weight scaled
    MOYA_KERNEL static bool scatterless(Bsdf & out, const float * node, Node kind, const spectrum::SampledSpectrum & scale,
        const spectrum::SampledSpectrum & weighed, const spectrum::RgbTable & table, const spectrum::SampledWavelengths & wavelengths) {
        switch (kind) {
            case Node::Holdout:
                out.holdout += weighed;
                return true;
            case Node::Emission:
                out.emission += scale * spectrum::illuminant(table, vectorAt(node, kNodeWeight) * vectorAt(node, kNodeFirst), wavelengths);
                return true;
            case Node::Medium:
                return true;
            default:
                return false;
        }
    }

    /**
     * The sum of a flattened tree's emission nodes, each its weight times its first colour, in
     * ACEScg, with no group's scale: what a layer above one takes is left out.
     **/
    MOYA_KERNEL static glm::vec3 emitted(const float * flat, std::uint32_t floats) {
        glm::vec3 out { 0.0F };
        const std::uint32_t count = countOf(flat, floats);
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            if (kindOf(node) == Node::Emission) {
                out += vectorAt(node, kNodeWeight) * vectorAt(node, kNodeFirst);
            }
        }
        return out;
    }

    /**
     * The share of each channel a blended material's flattened tree passes, in ACEScg. It is the
     * sum of its dielectric and transparent nodes, each its transmitted colour times its weight and
     * the weights of the layers it lies in. A layer's top takes nothing from what its base passes.
     **/
    MOYA_KERNEL static glm::vec3 clear(const float * flat, std::uint32_t floats) {
        glm::vec3 out { 0.0F };
        glm::vec3 scale[kMostGroups];
        for (glm::vec3 & each : scale) {
            each = glm::vec3 { 0.0F };
        }
        scale[0] = glm::vec3 { 1.0F };
        const std::uint32_t count = countOf(flat, floats);
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            const std::uint32_t group = groupOf(node, kNodeGroup);
            if (group >= kMostGroups) {
                continue;
            }
            const glm::vec3 weighed = scale[group] * vectorAt(node, kNodeWeight);
            const Node kind = kindOf(node);
            if (kind == Node::Dielectric) {
                out += weighed * vectorAt(node, kNodeSecond);
            } else if (kind == Node::Transparent) {
                out += weighed;
            } else if (const std::uint32_t top = groupOf(node, kNodeTop); kind == Node::Layer && top + 1U < kMostGroups) {
                scale[top] = weighed;
                scale[top + 1U] = weighed;
            }
        }
        return out;
    }

    /**
     * The medium a flattened tree's medium nodes enclose, with no group's scale, so what a layer
     * above one takes is left out. Its absorption is the sum of each node's weight times its
     * absorption. Each node's scattering, times its weight, joins the lobe of its anisotropy, or
     * else the first empty lobe, or else the last. Its index is the first node's that is above
     * zero, or zero. A medium of a surface emits nothing.
     **/
    MOYA_KERNEL static volume::Enclosed enclosed(const float * flat, std::uint32_t floats) {
        volume::Enclosed out;
        std::uint32_t lobes = 0;
        const std::uint32_t count = countOf(flat, floats);
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            if (kindOf(node) != Node::Medium) {
                continue;
            }
            const glm::vec3 weight = vectorAt(node, kNodeWeight);
            out.medium.absorption += weight * vectorAt(node, kNodeFirst);
            const float anisotropy = std::fmin(std::fmax(node[kNodeRoughness], -1.0F), 1.0F);
            std::uint32_t lobe = 0;
            while (lobe < lobes && out.medium.lobes[lobe].anisotropy != anisotropy) {
                ++lobe;
            }
            if (lobe == lobes && lobes < volume::kMostLobes) {
                out.medium.lobes[lobe].anisotropy = anisotropy;
                ++lobes;
            } else if (lobe == lobes) {
                lobe = volume::kMostLobes - 1U;
            }
            out.medium.lobes[lobe].scattering += weight * vectorAt(node, kNodeSecond);
            if (!(out.index > 0.0F) && node[kNodeIor] > 0.0F) {
                out.index = node[kNodeIor];
            }
        }
        return out;
    }

    /**
     * The medium below a flattened tree's first subsurface node, as
     * volume::openpbr::walkedOf() gives it the node's colour, mean free path and anisotropy, or an
     * empty medium for a tree of none. A medium of a surface emits nothing.
     **/
    MOYA_KERNEL static volume::Medium walked(const float * flat, std::uint32_t floats) {
        const std::uint32_t count = countOf(flat, floats);
        for (std::uint32_t i = 0; i < count; ++i) {
            const float * node = nodeAt(flat, i);
            if (kindOf(node) == Node::Subsurface) {
                return volume::openpbr::walkedOf(vectorAt(node, kNodeFirst), vectorAt(node, kNodeSecond), node[kNodeRoughness]);
            }
        }
        return volume::Medium {};
    }

    /**
     * Makes a BSDF the surface a path walking a subsurface meets from inside: one white diffuse
     * closure through the surface, of weight one. The walk entered by a diffuse closure, which
     * bends no light, so no index scales what leaves.
     **/
    MOYA_KERNEL static void walk(Bsdf & bsdf, const spectrum::SampledWavelengths & wavelengths) {
        bsdf.wavelengths = wavelengths;
        Closure out;
        out.model = Model::Diffuse;
        out.weight = spectrum::SampledSpectrum(1.0F);
        out.colour = spectrum::SampledSpectrum(1.0F);
        out.through = true;
        bsdf.add(out);
    }

    /**
     * The albedo a closure covers what lies below it with, at each wavelength, at outgoing's
     * cosine to its frame's normal, as a white one reflects it. A specular reflection under a thin
     * film covers what Layering::filmed() does not let through.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the albedos, then the wavelengths
    MOYA_KERNEL static spectrum::SampledSpectrum covers(const Closure & closure, const Albedos & albedos, const spectrum::SampledWavelengths & wavelengths,
        float cosine) {
        const float alpha = scattering::Compensation::alphaOf(closure.alpha);
        switch (closure.model) {
            case Model::Fuzz:
                return spectrum::SampledSpectrum(scattering::Fuzz::albedo(cosine, closure.roughness));
            case Model::Specular:
            case Model::Dielectric: {
                const float reflected = scattering::Specular::albedo(albedos, cosine, alpha, std::fmax(closure.ior, 1.0F / closure.ior));
                if (closure.model == Model::Specular && closure.filmed()) {
                    return spectrum::SampledSpectrum(1.0F) - Layering::filmed(closure, reflected, cosine, wavelengths);
                }
                return spectrum::SampledSpectrum(reflected);
            }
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
     * coat frame by the first that names another. It also holds whether a hair has made the
     * BSDF's fibre.
     **/
    struct Frames {
        bool shading { false };
        bool coat { false };
        bool fibred { false };

        /**
         * Puts a closure in the frame it names, claiming one when it names a frame not yet
         * claimed. An isotropic closure's frame is any frame of its normal.
         **/
        MOYA_KERNEL void place(Bsdf & out, Closure & closure, const surface::Frame & named, bool isotropic) {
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

    /** How many nodes a flattened tree of some floats holds that are read. **/
    MOYA_KERNEL static std::uint32_t countOf(const float * flat, std::uint32_t floats) {
        const std::uint32_t room = floats > 0U ? (floats - 1U) / kNodeFloats : 0U;
        const float counted = floats > 0U ? flat[0] : 0.0F;
        const float most = std::fmin(counted, static_cast<float>(room < kMostNodes ? room : kMostNodes));
        return counted > 0.0F ? static_cast<std::uint32_t>(most) : 0U;  // checked: above zero, and at most kMostNodes
    }

    /**
     * Makes the closure of a node and puts it in its frame, and gives whether the node makes one.
     * A layer, a holdout, an emission, a medium, a node of an unknown kind and a hair after the
     * first make none, and the hair's kind becomes unknown. The first hair makes the BSDF's fibre.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node, then its kind
    MOYA_KERNEL static bool placed(Bsdf & out, Frames & frames, const float * node, Node & kind, Closure & made, const spectrum::RgbTable & table,
        const Place & place) {
        if (kind == Node::Layer || kind == Node::Holdout || kind == Node::Emission || kind == Node::Medium || static_cast<std::uint32_t>(kind) >= kNodeKinds) {
            return false;
        }
        if (kind == Node::Hair) {
            if (frames.fibred) {
                kind = static_cast<Node>(kNodeKinds);
                return false;
            }
            frames.fibred = true;
            out.fibre = scattering::Hair::fibre(hairOf(node), table, out.wavelengths, place.offset);
            made.model = Model::Hair;
            made.weight = spectrum::SampledSpectrum(1.0F);
            made.roughness = std::sqrt(out.fibre.variance[0]);
            frames.place(out, made, place.fibre, false);
            return true;
        }
        made = closureOf(kind, node, table, out.wavelengths, out.outside);
        made.thin = made.thin || (place.thin && made.model == Model::Dielectric);
        if (made.walks && place.thin) {
            made.weight = made.seen;
            made.through = false;
            made.walks = false;
        }
        const surface::Frame named = surface::frameAbout(place.tangents, vectorAt(node, kNodeNormal), vectorAt(node, kNodeTangent), out.geometric, place.outgoing);
        // an isotropic closure reads no tangent, so any frame of its normal is its own
        frames.place(out, made, named, !(made.alpha.x != made.alpha.y));
        return true;
    }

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

    /** A node's label, as kNodeLabel holds it, or kNoLabel for none. **/
    MOYA_KERNEL static std::uint32_t labelOf(const float * node) {
        const float label = node[kNodeLabel];
        return label >= 1.0F && label < static_cast<float>(kNoLabel) ? static_cast<std::uint32_t>(label) - 1U : kNoLabel;
    }

    /** The parameters of a hair's node, as kNodeHairRoughnessTT lays them out. **/
    MOYA_KERNEL static surface::Hair hairOf(const float * node) {
        const auto pair = [node](std::uint32_t first) {
            return glm::vec2 { node[first], node[first + 1U] };
        };
        surface::Hair out;
        out.tintR = vectorAt(node, kNodeFirst);
        out.tintTT = vectorAt(node, kNodeSecond);
        out.tintTRT = vectorAt(node, kNodeThird);
        out.ior = node[kNodeIor];
        out.roughnessR = pair(kNodeRoughness);
        out.roughnessTT = pair(kNodeHairRoughnessTT);
        out.roughnessTRT = pair(kNodeHairRoughnessTRT);
        out.cuticleAngle = node[kNodeHairCuticle];
        out.absorption = vectorAt(node, kNodeHairAbsorption);
        return out;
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
            case Node::Subsurface:
                out.model = Model::Diffuse;
                out.through = true;
                out.walks = true;
                out.seen = first;
                break;
            case Node::Hair:
            case Node::Holdout:
            case Node::Emission:
            case Node::Medium:
            case Node::Layer:
                break;
        }
        return out;
    }
};

};  // namespace v3d::moya::kernel::bsdf
