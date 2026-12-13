/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// How a tree of OSL's closures becomes moya's flattened nodes. moya_osl compiles it for the CPU,
// and LLVM's Clang compiles it as CUDA into moya's services, so it reads only OSL's closure headers
// and the kernel's, and holds no table in memory.

#include <OSL/oslclosure.h>
#include <OSL/oslconfig.h>

#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/volume/openpbr/Interior.h>
#include <moya/libmoya/osl/library/internal/ClosureParameters.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library::internal {

/**
 * Flattens a tree of closures into kernel::bsdf::kFlattenedFloats floats, laid out as
 * kernel/bsdf/Nodes.h says. The nodes lie in the order a walk from the root meets them, a layer
 * before its top and its top before its base. A tree of more nodes than a flattened tree holds
 * keeps the first it meets. The walk holds at most kPending closures it has still to visit. Where a
 * tree's sums and layers nest deeper, it lets go of those it would visit last.
 *
 * - **MaterialX's closures** each make one node: oren_nayar_diffuse_bsdf an Oren-Nayar lobe,
 *   burley_diffuse_bsdf a Burley lobe, sheen_bsdf sheen, and translucent_bsdf a translucent lobe.
 *   dielectric_bsdf is a specular reflection while its transmission tint is black, and a
 *   dielectric otherwise. generalized_schlick_bsdf is a Schlick reflection while its transmission
 *   tint is black, and otherwise a dielectric of the index whose reflectance at normal incidence
 *   is its f0's mean. conductor_bsdf is a conductor, and transparent_bsdf passes light straight
 *   through. A thin film's keywords are read by a specular reflection and a conductor.
 *   chiang_hair_bsdf is a hair, each lobe's roughness its longitudinal one then its azimuthal one,
 *   and its normal and curve direction are not read, since a hair runs along its curve.
 * - **subsurface_bssrdf** is a subsurface node of its albedo, its radius as the mean free path in
 *   each channel, and its anisotropy. A path it carries into the surface walks the medium below
 *   it.
 * - **OSL's older closures**: diffuse is Lambert's reflection, oren_nayar an Oren-Nayar lobe of its
 *   sigma as its roughness, and translucent Lambert's through the surface, each white.
 *   microfacet's alphas are GGX's whatever its distribution, and it is a specular reflection, a
 *   dielectric that transmits alone, or one that does both, as refract is 0, 1 or 2. reflection
 *   is a smooth specular reflection of its index, or a mirror of an index of zero. refraction is a
 *   smooth dielectric that transmits alone, and transparent passes light straight through.
 * - **holdout** makes a holdout node of its weight. **emission** makes an emission node of its
 *   weight, a radiance of white, and **uniform_edf** one of its weight and its emittance.
 *   Background makes no node.
 * - **anisotropic_vdf and medium_vdf** each make a medium node, of an absorption and a scattering
 *   that are its extinction times one less its albedo and times its albedo. anisotropic_vdf gives
 *   its extinction. White light that crosses transmission_depth of a medium_vdf leaves it
 *   transmission_color, by Beer and Lambert's law, which gives its extinction, and a depth of zero
 *   gives none. Its index is its ior, and its priority is not read.
 * - **A microfacet closure's roughnesses are GGX's alphas**, as MaterialX's closures take them.
 * - **Each node of a closure carries its label**, numbered as kernel::bsdf::kNodeLabel holds it:
 *   one more than its place among the render's labels, or zero. Labels numbers it through its
 *   label(). That takes the hash of the label's text, as OSL hashes a string. It gives one more
 *   than its place, or zero for a label the render does not hold. A closure with no label, and a
 *   layer, carry none.
 **/
template <typename Labels>
class Flattener final : private ClosureParameters {
 public:
    /** The most closures a walk holds still to visit. **/
    static constexpr std::uint32_t kPending = 2U * kernel::bsdf::kMostNodes;

    /**
     * @param out where the nodes are written, kernel::bsdf::kFlattenedFloats floats
     * @param labels what numbers a closure's label, which outlives the flattener
     **/
    OSL_HOSTDEVICE Flattener(float * out, const Labels & labels) : out_(out), labels_(&labels) {
        for (std::uint32_t i = 0; i < kernel::bsdf::kFlattenedFloats; ++i) {
            out_[i] = 0.0F;
        }
    }

    /** Flattens a tree, which may be null, as the class says. **/
    OSL_HOSTDEVICE void flatten(const OSL::ClosureColor * tree) {
        pushed(Pending { .closure = tree, .weight = OSL::Color3(1.0F), .group = 0U });
        while (count_ > 0U) {
            --count_;
            const Pending at = pending_[count_];
            if (at.closure == nullptr) {
                continue;
            }
            if (at.closure->id == OSL::ClosureColor::MUL) {
                const OSL::ClosureMul * product = at.closure->as_mul();
                pushed(Pending { .closure = product->closure, .weight = at.weight * product->weight, .group = at.group });
                continue;
            }
            if (at.closure->id == OSL::ClosureColor::ADD) {
                const OSL::ClosureAdd * sum = at.closure->as_add();
                pushedBoth(Pending { .closure = sum->closureA, .weight = at.weight, .group = at.group },
                    Pending { .closure = sum->closureB, .weight = at.weight, .group = at.group });
                continue;
            }
            const OSL::ClosureComponent * component = at.closure->as_comp();
            label_ = numbered(labelOf(component));
            leaf(component, at.weight * OSL::Color3(component->w.x, component->w.y, component->w.z), at.group);
        }
    }

 private:
    using Node = kernel::bsdf::Node;

    /** A closure still to visit, of a weight in a group. **/
    struct Pending {
        const OSL::ClosureColor * closure { nullptr };
        OSL::Color3 weight { 0.0F };
        std::uint32_t group { 0 };
    };

    /**
     * Holds a closure to visit next. Where the walk holds no more, it lets go of the closure it
     * would visit last.
     **/
    OSL_HOSTDEVICE void pushed(const Pending & next) {
        if (count_ == kPending) {
            for (std::uint32_t i = 1; i < kPending; ++i) {
                pending_[i - 1U] = pending_[i];
            }
            --count_;
        }
        pending_[count_] = next;
        ++count_;
    }

    /** Holds two closures to visit next, the first before the second. **/
    OSL_HOSTDEVICE void pushedBoth(const Pending & first, const Pending & second) {
        pushed(second);
        pushed(first);
    }

    /**
     * The label a closure is given, or an empty one for a closure that takes none. OSL gives a
     * closure's strings as their hashes.
     **/
    OSL_HOSTDEVICE static OSL::ustringhash labelOf(const OSL::ClosureComponent * component) {
        switch (component->id) {
            case kDiffuse:
            case kTranslucent:
                return component->as<Normal>()->label;
            case kOrenNayar:
                return component->as<Sigma>()->label;
            case kMicrofacet:
                return component->as<Microfacet>()->label;
            case kReflection:
            case kRefraction:
                return component->as<Indexed>()->label;
            case kTransparent:
            case kMxTransparent:
                return component->as<Labelled>()->label;
            case kMxOrenNayar:
            case kMxBurley:
            case kMxSheen:
                return component->as<Rough>()->label;
            case kMxTranslucent:
                return component->as<Albedo>()->label;
            case kMxDielectric:
                return component->as<Dielectric>()->label;
            case kMxConductor:
                return component->as<Conductor>()->label;
            case kMxSchlick:
                return component->as<Schlick>()->label;
            case kMxSubsurface:
                return component->as<Subsurface>()->label;
            case kMxUniformEdf:
                return component->as<Emittance>()->label;
            case kMxAnisotropicVdf:
                return component->as<Anisotropic>()->label;
            case kMxMediumVdf:
                return component->as<Medium>()->label;
            case kMxHair:
                return component->as<Fibre>()->label;
            default:
                return {};
        }
    }

    /** A new node of a kind in a group, of a weight, or null when the tree is full. **/
    OSL_HOSTDEVICE float * node(Node kind, std::uint32_t group, const OSL::Color3 & weight) {
        const auto count = static_cast<std::uint32_t>(out_[0]);
        if (count >= kernel::bsdf::kMostNodes) {
            return nullptr;
        }
        out_[0] = static_cast<float>(count + 1U);
        float * const made = out_ + 1U + (static_cast<std::size_t>(count) * kernel::bsdf::kNodeFloats);
        made[kernel::bsdf::kNodeKind] = static_cast<float>(kind);
        made[kernel::bsdf::kNodeGroup] = static_cast<float>(group);
        written(made, kernel::bsdf::kNodeWeight, weight);
        made[kernel::bsdf::kNodeLabel] = kind == Node::Layer ? 0.0F : label_;
        return made;
    }

    /** A label as kernel::bsdf::kNodeLabel holds it, as Labels numbers it, and zero for none. **/
    OSL_HOSTDEVICE float numbered(const OSL::ustringhash & label) const {
        if (label.empty()) {
            return 0.0F;
        }
        return static_cast<float>(labels_->label(label.hash()));
    }

    /** A node of a kind with a normal and a tangent, or null when the tree is full. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the normal, then the tangent
    OSL_HOSTDEVICE float * oriented(Node kind, std::uint32_t group, const OSL::Color3 & weight, const OSL::Vec3 & normal, const OSL::Vec3 & tangent) {
        float * const made = node(kind, group, weight);
        if (made != nullptr) {
            written(made, kernel::bsdf::kNodeNormal, normal);
            written(made, kernel::bsdf::kNodeTangent, tangent);
        }
        return made;
    }

    /** A node of a kind whose first colour is an albedo, with a roughness. **/
    OSL_HOSTDEVICE void albedoed(Node kind, std::uint32_t group, const OSL::Color3 & weight, const OSL::Vec3 & normal, const OSL::Color3 & albedo, float roughness = 0.0F) {
        float * const made = oriented(kind, group, weight, normal, OSL::Vec3(0.0F));
        if (made != nullptr) {
            written(made, kernel::bsdf::kNodeFirst, albedo);
            made[kernel::bsdf::kNodeRoughness] = roughness;
        }
    }

    /** A subsurface node of a subsurface_bssrdf: its albedo, its radius and its anisotropy. **/
    OSL_HOSTDEVICE void subsurfaced(const Subsurface & subsurface, const OSL::Color3 & weight, std::uint32_t group) {
        float * const made = oriented(Node::Subsurface, group, weight, subsurface.N, OSL::Vec3(0.0F));
        if (made != nullptr) {
            written(made, kernel::bsdf::kNodeFirst, subsurface.albedo);
            written(made, kernel::bsdf::kNodeSecond, subsurface.radius);
            made[kernel::bsdf::kNodeRoughness] = subsurface.anisotropy;
        }
    }

    /**
     * A microfacet node of a kind: its alphas and its index, its first colour and second, and a
     * thin film.
     **/
    struct Facets {
        OSL::Vec3 normal { 0.0F };
        OSL::Vec3 tangent { 0.0F };
        float x { 0.0F };
        float y { 0.0F };
        float ior { 0.0F };
        OSL::Color3 first { 1.0F };
        OSL::Color3 second { 0.0F };
        float film { 0.0F };
        float filmIor { 0.0F };
    };

    /** Adds a microfacet node of a kind, as a Facets gives it, and gives it. **/
    OSL_HOSTDEVICE float * faceted(Node kind, std::uint32_t group, const OSL::Color3 & weight, const Facets & facets) {
        float * const made = oriented(kind, group, weight, facets.normal, facets.tangent);
        if (made != nullptr) {
            written(made, kernel::bsdf::kNodeFirst, facets.first);
            written(made, kernel::bsdf::kNodeSecond, facets.second);
            made[kernel::bsdf::kNodeRoughness] = facets.x;
            made[kernel::bsdf::kNodeRoughness + 1U] = facets.y;
            made[kernel::bsdf::kNodeIor] = facets.ior;
            made[kernel::bsdf::kNodeFilm] = facets.film;
            made[kernel::bsdf::kNodeFilm + 1U] = facets.filmIor;
        }
        return made;
    }

    /** Adds the node of a layer, and holds its top and then its base to visit next. **/
    OSL_HOSTDEVICE void layered(const Layered & layer, const OSL::Color3 & weight, std::uint32_t group) {
        float * const made = node(Node::Layer, group, weight);
        if (made == nullptr) {
            return;
        }
        const std::uint32_t top = ++groups_;
        const std::uint32_t base = ++groups_;
        made[kernel::bsdf::kNodeTop] = static_cast<float>(top);
        pushedBoth(Pending { .closure = layer.top, .weight = OSL::Color3(1.0F), .group = top },
            Pending { .closure = layer.base, .weight = OSL::Color3(1.0F), .group = base });
    }

    /** The index whose reflectance at normal incidence is a colour's mean. **/
    OSL_HOSTDEVICE static float indexOf(const OSL::Color3 & normal) {
        constexpr float kMostReflectance = 0.9999F;
        const float mean = std::clamp((normal.x + normal.y + normal.z) / 3.0F, 0.0F, kMostReflectance);
        const float root = std::sqrt(mean);
        return (1.0F + root) / (1.0F - root);
    }

    /** Adds the node or nodes of a closure that is not a sum or a product. **/
    OSL_HOSTDEVICE void leaf(const OSL::ClosureComponent * component, const OSL::Color3 & weight, std::uint32_t group) {
        switch (component->id) {
            case kDiffuse:
            case kTranslucent:
                albedoed(component->id == kDiffuse ? Node::Diffuse : Node::Translucent, group, weight, component->as<Normal>()->N, OSL::Color3(1.0F));
                return;
            case kOrenNayar: {
                const Sigma * sigma = component->as<Sigma>();
                albedoed(Node::OrenNayar, group, weight, sigma->N, OSL::Color3(1.0F), sigma->sigma);
                return;
            }
            case kMxOrenNayar:
            case kMxBurley:
            case kMxSheen: {
                const Rough * rough = component->as<Rough>();
                Node kind = Node::Sheen;
                if (component->id != kMxSheen) {
                    kind = component->id == kMxOrenNayar ? Node::OrenNayar : Node::Burley;
                }
                albedoed(kind, group, weight, rough->N, rough->albedo, rough->roughness);
                return;
            }
            case kMxTranslucent:
                albedoed(Node::Translucent, group, weight, component->as<Albedo>()->N, component->as<Albedo>()->albedo);
                return;
            case kMxSubsurface:
                subsurfaced(*component->as<Subsurface>(), weight, group);
                return;
            case kMxHair:
                haired(*component->as<Fibre>(), weight, group);
                return;
            default:
                glossy(component, weight, group);
                return;
        }
    }

    /** Adds the node of a closure that is a microfacet lobe, a mirror, or none of moya's. **/
    OSL_HOSTDEVICE void glossy(const OSL::ClosureComponent * component, const OSL::Color3 & weight, std::uint32_t group) {
        switch (component->id) {
            case kMicrofacet: {
                const Microfacet * facet = component->as<Microfacet>();
                const Node kind = facet->refract == 0 ? Node::Specular : Node::Dielectric;
                faceted(kind, group, weight,
                    Facets { .normal = facet->N, .tangent = facet->U, .x = facet->xalpha, .y = facet->yalpha, .ior = facet->eta,
                        .first = OSL::Color3(facet->refract == 1 ? 0.0F : 1.0F), .second = OSL::Color3(1.0F) });
                return;
            }
            case kReflection:
            case kRefraction: {
                const Indexed * indexed = component->as<Indexed>();
                if (component->id == kReflection && !(indexed->eta > 0.0F)) {
                    oriented(Node::Mirror, group, weight, indexed->N, OSL::Vec3(0.0F));
                    return;
                }
                const bool refracts = component->id == kRefraction;
                faceted(refracts ? Node::Dielectric : Node::Specular, group, weight,
                    Facets { .normal = indexed->N, .tangent = OSL::Vec3(0.0F), .ior = indexed->eta, .first = OSL::Color3(refracts ? 0.0F : 1.0F),
                        .second = OSL::Color3(1.0F) });
                return;
            }
            case kTransparent:
            case kMxTransparent:
                node(Node::Transparent, group, weight);
                return;
            case kHoldout:
                node(Node::Holdout, group, weight);
                return;
            case kEmission:
            case kMxUniformEdf: {
                float * const made = node(Node::Emission, group, weight);
                if (made != nullptr) {
                    written(made, kernel::bsdf::kNodeFirst, component->id == kEmission ? OSL::Color3(1.0F) : component->as<Emittance>()->emittance);
                }
                return;
            }
            case kMxAnisotropicVdf: {
                const Anisotropic * vdf = component->as<Anisotropic>();
                medium(group, weight, vdf->albedo, vdf->extinction, vdf->anisotropy, 0.0F);
                return;
            }
            case kMxMediumVdf: {
                const Medium * vdf = component->as<Medium>();
                medium(group, weight, vdf->albedo, extinctionOf(*vdf), vdf->anisotropy, vdf->ior);
                return;
            }
            case kMxDielectric: {
                const Dielectric * dielectric = component->as<Dielectric>();
                faceted(black(dielectric->transmission_tint) ? Node::Specular : Node::Dielectric, group, weight,
                    Facets { .normal = dielectric->N, .tangent = dielectric->U, .x = dielectric->roughness_x, .y = dielectric->roughness_y,
                        .ior = dielectric->ior, .first = dielectric->reflection_tint, .second = dielectric->transmission_tint,
                        .film = dielectric->thinfilm_thickness, .filmIor = dielectric->thinfilm_ior });
                return;
            }
            case kMxConductor: {
                const Conductor * conductor = component->as<Conductor>();
                faceted(Node::Conductor, group, weight,
                    Facets { .normal = conductor->N, .tangent = conductor->U, .x = conductor->roughness_x, .y = conductor->roughness_y,
                        .first = conductor->ior, .second = conductor->extinction, .film = conductor->thinfilm_thickness, .filmIor = conductor->thinfilm_ior });
                return;
            }
            case kMxSchlick:
                schlick(*component->as<Schlick>(), weight, group);
                return;
            case kLayer:
                layered(*component->as<Layered>(), weight, group);
                return;
            default:
                return;
        }
    }

    /**
     * Adds a generalized_schlick_bsdf: a Schlick reflection while its transmission tint is
     * black, and otherwise a dielectric of the index its f0 gives.
     **/
    OSL_HOSTDEVICE void schlick(const Schlick & given, const OSL::Color3 & weight, std::uint32_t group) {
        const Facets facets { .normal = given.N, .tangent = given.U, .x = given.roughness_x, .y = given.roughness_y, .ior = given.exponent,
            .first = given.reflection_tint, .second = given.f0 };
        if (!black(given.transmission_tint)) {
            Facets transmits = facets;
            transmits.ior = indexOf(given.f0);
            transmits.second = given.transmission_tint;
            faceted(Node::Dielectric, group, weight, transmits);
            return;
        }
        float * const made = faceted(Node::Schlick, group, weight, facets);
        if (made != nullptr) {
            written(made, kernel::bsdf::kNodeThird, given.f90);
            made[kernel::bsdf::kNodeFilm] = 0.0F;
            made[kernel::bsdf::kNodeFilm + 1U] = 0.0F;
        }
    }

    /** Adds a chiang_hair_bsdf's node, laid out as kernel::bsdf::kNodeHairRoughnessTT says. **/
    OSL_HOSTDEVICE void haired(const Fibre & fibre, const OSL::Color3 & weight, std::uint32_t group) {
        float * const made = node(Node::Hair, group, weight);
        if (made == nullptr) {
            return;
        }
        written(made, kernel::bsdf::kNodeFirst, fibre.tint_R);
        written(made, kernel::bsdf::kNodeSecond, fibre.tint_TT);
        written(made, kernel::bsdf::kNodeThird, fibre.tint_TRT);
        made[kernel::bsdf::kNodeIor] = fibre.ior;
        made[kernel::bsdf::kNodeRoughness] = fibre.longitudual_roughness_R;
        made[kernel::bsdf::kNodeRoughness + 1U] = fibre.azimuthal_roughness_R;
        made[kernel::bsdf::kNodeHairRoughnessTT] = fibre.longitudual_roughness_TT;
        made[kernel::bsdf::kNodeHairRoughnessTT + 1U] = fibre.azimuthal_roughness_TT;
        made[kernel::bsdf::kNodeHairRoughnessTRT] = fibre.longitudual_roughness_TRT;
        made[kernel::bsdf::kNodeHairRoughnessTRT + 1U] = fibre.azimuthal_roughness_TRT;
        made[kernel::bsdf::kNodeHairCuticle] = fibre.cuticle_angle;
        written(made, kernel::bsdf::kNodeHairAbsorption, fibre.absorption_coefficient);
    }

    /**
     * Adds a medium node of an albedo and an extinction: an absorption of the extinction times
     * one less the albedo, and a scattering of the extinction times the albedo.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the albedo, then the extinction
    OSL_HOSTDEVICE void medium(std::uint32_t group, const OSL::Color3 & weight, const OSL::Color3 & albedo, const OSL::Color3 & extinction, float anisotropy, float ior) {
        float * const made = node(Node::Medium, group, weight);
        if (made == nullptr) {
            return;
        }
        const OSL::Color3 held(std::clamp(albedo.x, 0.0F, 1.0F), std::clamp(albedo.y, 0.0F, 1.0F), std::clamp(albedo.z, 0.0F, 1.0F));
        const OSL::Color3 positive(positiveOf(extinction.x), positiveOf(extinction.y), positiveOf(extinction.z));
        written(made, kernel::bsdf::kNodeFirst, positive * (OSL::Color3(1.0F) - held));
        written(made, kernel::bsdf::kNodeSecond, positive * held);
        made[kernel::bsdf::kNodeRoughness] = anisotropy;
        made[kernel::bsdf::kNodeIor] = ior;
    }

    /**
     * The extinction of a medium_vdf: what leaves transmission_color of white light that
     * passes transmission_depth, or none at a depth of zero.
     **/
    OSL_HOSTDEVICE static OSL::Color3 extinctionOf(const Medium & vdf) {
        if (!(vdf.transmission_depth > 0.0F)) {
            return OSL::Color3(0.0F);
        }
        const auto through = [&vdf](float colour) {
            return -std::log(std::clamp(colour, kernel::volume::openpbr::kLeastTransmittance, 1.0F)) / vdf.transmission_depth;
        };
        return OSL::Color3(through(vdf.transmission_color.x), through(vdf.transmission_color.y), through(vdf.transmission_color.z));
    }

    /** Writes a vector of three floats into a node from a first. **/
    template <typename V>
    OSL_HOSTDEVICE static void written(float * node, std::uint32_t at, const V & value) {
        node[at] = value.x;
        node[at + 1U] = value.y;
        node[at + 2U] = value.z;
    }

    /** A value, or zero where it is not above zero. **/
    OSL_HOSTDEVICE static float positiveOf(float value) {
        return value > 0.0F ? value : 0.0F;
    }

    /** Whether a colour is black. **/
    OSL_HOSTDEVICE static bool black(const OSL::Color3 & colour) {
        return !(colour.x > 0.0F) && !(colour.y > 0.0F) && !(colour.z > 0.0F);
    }

    float * out_ { nullptr };
    const Labels * labels_ { nullptr };
    std::array<Pending, kPending> pending_ {};
    std::uint32_t count_ { 0 };
    std::uint32_t groups_ { 0 };
    float label_ { 0.0F };
};

};  // namespace v3d::moya::osl::library::internal
