/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/genclosure.h>
#include <OSL/oslclosure.h>
#include <OSL/oslconfig.h>
#include <OSL/oslexec.h>
#include <OpenImageIO/strutil.h>
#include <OpenImageIO/typedesc.h>
#include <OpenImageIO/ustring.h>

#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/volume/openpbr/Interior.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace v3d::moya::osl::library::internal {

/** The closures moya_osl registers with OSL, and how a tree of them is flattened. **/
class Closures final {
 public:
    /**
     * Registers the closures moya renders with a shading system: MaterialX's, and OSL's older
     * standard ones, diffuse, oren_nayar, translucent, microfacet, reflection, refraction,
     * transparent, emission, background and holdout. Each takes a "label" keyword but emission,
     * background, holdout and layer. A shader that calls any other closure, such as one of Cycles'
     * own, makes no group.
     **/
    static void registerAll(OSL::ShadingSystem & system);

    /**
     * Flattens a tree of closures into kernel::bsdf::kFlattenedFloats floats, laid out as
     * kernel/bsdf/Nodes.h says. The nodes lie in the order a walk from the root meets them, a layer
     * before its top and its top before its base. A tree of more nodes than a flattened tree holds
     * keeps the first it meets.
     *
     * - **MaterialX's closures** each make one node: oren_nayar_diffuse_bsdf an Oren-Nayar lobe,
     *   burley_diffuse_bsdf a Burley lobe, sheen_bsdf sheen, and translucent_bsdf a translucent
     *   lobe. dielectric_bsdf is a specular reflection while its transmission tint is black, and a
     *   dielectric otherwise. generalized_schlick_bsdf is a Schlick reflection while its
     *   transmission tint is black, and otherwise a dielectric of the index whose reflectance at
     *   normal incidence is its f0's mean. conductor_bsdf is a conductor, and transparent_bsdf
     *   passes light straight through. A thin film's keywords are read by a specular reflection and
     *   a conductor. chiang_hair_bsdf is a hair, each lobe's roughness its longitudinal one then
     *   its azimuthal one, and its normal and curve direction are not read, since a hair runs
     *   along its curve.
     * - **subsurface_bssrdf** is Lambert's reflection of its albedo.
     * - **OSL's older closures**: diffuse is Lambert's reflection, oren_nayar an Oren-Nayar lobe of
     *   its sigma as its roughness, and translucent Lambert's through the surface, each white.
     *   microfacet's alphas are GGX's whatever its distribution, and it is a specular
     *   reflection, a dielectric that transmits alone, or one that does both, as refract is 0, 1
     *   or 2. reflection is a smooth specular reflection of its index, or a mirror of an index of
     *   zero. refraction is a smooth dielectric that transmits alone, and transparent passes light
     *   straight through.
     * - **holdout** makes a holdout node of its weight. **emission** makes an emission node of its
     *   weight, a radiance of white, and **uniform_edf** one of its weight and its emittance.
     *   Background makes no node.
     * - **anisotropic_vdf and medium_vdf** each make a medium node, of an absorption and a
     *   scattering that are its extinction times one less its albedo and times its albedo.
     *   anisotropic_vdf gives its extinction. White light that crosses transmission_depth of a
     *   medium_vdf leaves it transmission_color, by Beer and Lambert's law, which gives its
     *   extinction, and a depth of zero gives none. Its index is its ior, and its priority is not
     *   read.
     * - **A microfacet closure's roughnesses are GGX's alphas**, as MaterialX's closures take them.
     * - **Each node of a closure carries its label**, numbered by its place among the render's
     *   labels, as kernel::bsdf::kNodeLabel holds it. A label they do not hold, and a layer, carry
     *   none.
     **/
    static void flatten(const OSL::ClosureColor * tree, float * out, std::span<const char * const> labels);

 private:
    using Node = kernel::bsdf::Node;

    /** The id each closure is registered with. OSL's ids for sums and products lie below zero. **/
    enum Id : std::uint8_t {
        kDiffuse = 1,
        kOrenNayar,
        kTranslucent,
        kMicrofacet,
        kReflection,
        kRefraction,
        kTransparent,
        kEmission,
        kBackground,
        kHoldout,
        kMxOrenNayar,
        kMxBurley,
        kMxSheen,
        kMxTranslucent,
        kMxDielectric,
        kMxConductor,
        kMxSchlick,
        kMxTransparent,
        kMxSubsurface,
        kMxUniformEdf,
        kMxAnisotropicVdf,
        kMxMediumVdf,
        kMxHair,
        kLayer
    };

    /** The parameters of a closure of none. **/
    struct Nothing {
        int unused { 0 };
    };

    /** diffuse and translucent: a normal. **/
    struct Normal {
        OSL::Vec3 N;
        OSL::ustringhash label;
    };

    /** oren_nayar: a normal and sigma. **/
    struct Sigma {
        OSL::Vec3 N;
        float sigma { 0.0F };
        OSL::ustringhash label;
    };

    /** microfacet. **/
    struct Microfacet {
        OSL::ustringhash distribution;
        OSL::Vec3 N;
        OSL::Vec3 U;
        float xalpha { 0.0F };
        float yalpha { 0.0F };
        float eta { 0.0F };
        int refract { 0 };
        OSL::ustringhash label;
    };

    /** reflection and refraction: a normal and an index. **/
    struct Indexed {
        OSL::Vec3 N;
        float eta { 0.0F };
        OSL::ustringhash label;
    };

    /** oren_nayar_diffuse_bsdf, burley_diffuse_bsdf and sheen_bsdf. **/
    struct Rough {
        OSL::Vec3 N;
        OSL::Color3 albedo;
        float roughness { 0.0F };
        OSL::ustringhash label;
        int energy_compensation { 0 };
    };

    /** translucent_bsdf. **/
    struct Albedo {
        OSL::Vec3 N;
        OSL::Color3 albedo;
        OSL::ustringhash label;
    };

    /** dielectric_bsdf. **/
    struct Dielectric {
        OSL::Vec3 N;
        OSL::Vec3 U;
        OSL::Color3 reflection_tint;
        OSL::Color3 transmission_tint;
        float roughness_x { 0.0F };
        float roughness_y { 0.0F };
        float ior { 0.0F };
        OSL::ustringhash distribution;
        OSL::ustringhash label;
        float thinfilm_thickness { 0.0F };
        float thinfilm_ior { 0.0F };
    };

    /** conductor_bsdf. **/
    struct Conductor {
        OSL::Vec3 N;
        OSL::Vec3 U;
        float roughness_x { 0.0F };
        float roughness_y { 0.0F };
        OSL::Color3 ior;
        OSL::Color3 extinction;
        OSL::ustringhash distribution;
        OSL::ustringhash label;
        float thinfilm_thickness { 0.0F };
        float thinfilm_ior { 0.0F };
    };

    /** generalized_schlick_bsdf. **/
    struct Schlick {
        OSL::Vec3 N;
        OSL::Vec3 U;
        OSL::Color3 reflection_tint;
        OSL::Color3 transmission_tint;
        float roughness_x { 0.0F };
        float roughness_y { 0.0F };
        OSL::Color3 f0;
        OSL::Color3 f90;
        float exponent { 0.0F };
        OSL::ustringhash distribution;
        OSL::ustringhash label;
        float thinfilm_thickness { 0.0F };
        float thinfilm_ior { 0.0F };
    };

    /** transparent and transparent_bsdf. **/
    struct Labelled {
        OSL::ustringhash label;
    };

    /** subsurface_bssrdf. **/
    struct Subsurface {
        OSL::Vec3 N;
        OSL::Color3 albedo;
        OSL::Color3 radius;
        float anisotropy { 0.0F };
        OSL::ustringhash label;
    };

    /** uniform_edf. **/
    struct Emittance {
        OSL::Color3 emittance;
        OSL::ustringhash label;
    };

    /** anisotropic_vdf. **/
    struct Anisotropic {
        OSL::Color3 albedo;
        OSL::Color3 extinction;
        float anisotropy { 0.0F };
        OSL::ustringhash label;
    };

    /** medium_vdf. **/
    struct Medium {
        OSL::Color3 albedo;
        float transmission_depth { 0.0F };
        OSL::Color3 transmission_color;
        float anisotropy { 0.0F };
        float ior { 0.0F };
        int priority { 0 };
        OSL::ustringhash label;
    };

    /** chiang_hair_bsdf, as stdosl.h declares it. **/
    struct Fibre {
        OSL::Vec3 N;
        OSL::Vec3 curve_direction;
        OSL::Color3 tint_R;
        OSL::Color3 tint_TT;
        OSL::Color3 tint_TRT;
        float ior { 0.0F };
        float longitudual_roughness_R { 0.0F };
        float longitudual_roughness_TT { 0.0F };
        float longitudual_roughness_TRT { 0.0F };
        float azimuthal_roughness_R { 0.0F };
        float azimuthal_roughness_TT { 0.0F };
        float azimuthal_roughness_TRT { 0.0F };
        float cuticle_angle { 0.0F };
        OSL::Color3 absorption_coefficient;
        OSL::ustringhash label;
    };

    /** layer: a top over a base. **/
    struct Layered {
        const OSL::ClosureColor * top { nullptr };
        const OSL::ClosureColor * base { nullptr };
    };

    /** A parameter of a closure: its type, where it lies, its size, and its keyword or none. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - where it lies, then its size
    static OSL::ClosureParam parameter(OSL::TypeDesc type, std::size_t offset, std::size_t size, const char * key = nullptr) {
        return OSL::ClosureParam { .type = type, .offset = static_cast<int>(offset), .key = key, .field_size = static_cast<int>(size) };
    }

    /** The parameter that ends a closure's list. **/
    template <typename T>
    static OSL::ClosureParam finished() {
        return OSL::ClosureParam { .type = OSL::TypeDesc(), .offset = static_cast<int>(sizeof(T)), .key = nullptr, .field_size = static_cast<int>(alignof(T)) };
    }

    /** Registers one closure of a name and an id with its parameters, the last finished(). **/
    static void add(OSL::ShadingSystem & system, const char * name, Id id, const std::vector<OSL::ClosureParam> & parameters) {
        system.register_closure(name, id, parameters.data(), nullptr, nullptr);
    }

    /**
     * The label a closure is given, or an empty one for a closure that takes none. OSL gives a
     * closure's strings as their hashes.
     **/
    static OSL::ustringhash labelOf(const OSL::ClosureComponent * component) {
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

    /** Flattens a tree into nodes, as flatten() says. **/
    class Flattener final {
     public:
        Flattener(std::span<float> out, std::span<const char * const> labels) : out_(out), labels_(labels) {
            std::ranges::fill(out_, 0.0F);
        }

        /** Walks a tree of a weight in a group, adding a node for each leaf and each layer. **/
        void walk(const OSL::ClosureColor * closure, const OSL::Color3 & weight, std::uint32_t group) {
            if (closure == nullptr) {
                return;
            }
            if (closure->id == OSL::ClosureColor::MUL) {
                const OSL::ClosureMul * product = closure->as_mul();
                walk(product->closure, weight * product->weight, group);
                return;
            }
            if (closure->id == OSL::ClosureColor::ADD) {
                const OSL::ClosureAdd * sum = closure->as_add();
                walk(sum->closureA, weight, group);
                walk(sum->closureB, weight, group);
                return;
            }
            const OSL::ClosureComponent * component = closure->as_comp();
            label_ = numbered(labelOf(component));
            leaf(component, weight * OSL::Color3(component->w.x, component->w.y, component->w.z), group);
        }

     private:
        /** A new node of a kind in a group, of a weight, or none when the tree is full. **/
        std::span<float> node(Node kind, std::uint32_t group, const OSL::Color3 & weight) {
            const auto count = static_cast<std::uint32_t>(out_[0]);
            if (count >= kernel::bsdf::kMostNodes) {
                return {};
            }
            out_[0] = static_cast<float>(count + 1U);
            const std::span<float> made = out_.subspan(1U + (count * kernel::bsdf::kNodeFloats), kernel::bsdf::kNodeFloats);
            made[kernel::bsdf::kNodeKind] = static_cast<float>(kind);
            made[kernel::bsdf::kNodeGroup] = static_cast<float>(group);
            written(made, kernel::bsdf::kNodeWeight, weight);
            made[kernel::bsdf::kNodeLabel] = kind == Node::Layer ? 0.0F : label_;
            return made;
        }

        /**
         * A label as kernel::bsdf::kNodeLabel holds it: one more than its place, or zero. A label's
         * hash is its text's, as Strutil::strhash() gives it.
         **/
        float numbered(const OSL::ustringhash & label) const {
            if (label.empty()) {
                return 0.0F;
            }
            for (std::size_t i = 0; i < labels_.size(); ++i) {
                if (labels_[i] != nullptr && label.hash() == OIIO::Strutil::strhash(labels_[i])) {
                    return static_cast<float>(i + 1U);
                }
            }
            return 0.0F;
        }

        /** A node of a kind with a normal and a tangent, or none when the tree is full. **/
        // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the normal, then the tangent
        std::span<float> oriented(Node kind, std::uint32_t group, const OSL::Color3 & weight, const OSL::Vec3 & normal, const OSL::Vec3 & tangent) {
            const std::span<float> made = node(kind, group, weight);
            if (!made.empty()) {
                written(made, kernel::bsdf::kNodeNormal, normal);
                written(made, kernel::bsdf::kNodeTangent, tangent);
            }
            return made;
        }

        /** A node of a kind whose first colour is an albedo, with a roughness. **/
        void albedoed(Node kind, std::uint32_t group, const OSL::Color3 & weight, const OSL::Vec3 & normal, const OSL::Color3 & albedo, float roughness = 0.0F) {
            const std::span<float> made = oriented(kind, group, weight, normal, OSL::Vec3(0.0F));
            if (!made.empty()) {
                written(made, kernel::bsdf::kNodeFirst, albedo);
                made[kernel::bsdf::kNodeRoughness] = roughness;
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
        std::span<float> faceted(Node kind, std::uint32_t group, const OSL::Color3 & weight, const Facets & facets) {
            const std::span<float> made = oriented(kind, group, weight, facets.normal, facets.tangent);
            if (!made.empty()) {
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

        /** Adds the nodes of a layer and of its top and its base. **/
        void layered(const Layered & layer, const OSL::Color3 & weight, std::uint32_t group) {
            const std::span<float> made = node(Node::Layer, group, weight);
            if (made.empty()) {
                return;
            }
            const std::uint32_t top = ++groups_;
            const std::uint32_t base = ++groups_;
            made[kernel::bsdf::kNodeTop] = static_cast<float>(top);
            walk(layer.top, OSL::Color3(1.0F), top);
            walk(layer.base, OSL::Color3(1.0F), base);
        }

        /** The index whose reflectance at normal incidence is a colour's mean. **/
        static float indexOf(const OSL::Color3 & normal) {
            constexpr float kMostReflectance = 0.9999F;
            const float mean = std::clamp((normal.x + normal.y + normal.z) / 3.0F, 0.0F, kMostReflectance);
            const float root = std::sqrt(mean);
            return (1.0F + root) / (1.0F - root);
        }

        /** Adds the node or nodes of a closure that is not a sum or a product. **/
        void leaf(const OSL::ClosureComponent * component, const OSL::Color3 & weight, std::uint32_t group) {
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
                    albedoed(Node::Diffuse, group, weight, component->as<Subsurface>()->N, component->as<Subsurface>()->albedo);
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
        void glossy(const OSL::ClosureComponent * component, const OSL::Color3 & weight, std::uint32_t group) {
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
                    const std::span<float> made = node(Node::Emission, group, weight);
                    if (!made.empty()) {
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
        void schlick(const Schlick & given, const OSL::Color3 & weight, std::uint32_t group) {
            const Facets facets { .normal = given.N, .tangent = given.U, .x = given.roughness_x, .y = given.roughness_y, .ior = given.exponent,
                .first = given.reflection_tint, .second = given.f0 };
            if (!black(given.transmission_tint)) {
                Facets transmits = facets;
                transmits.ior = indexOf(given.f0);
                transmits.second = given.transmission_tint;
                faceted(Node::Dielectric, group, weight, transmits);
                return;
            }
            const std::span<float> made = faceted(Node::Schlick, group, weight, facets);
            if (!made.empty()) {
                written(made, kernel::bsdf::kNodeThird, given.f90);
                made[kernel::bsdf::kNodeFilm] = 0.0F;
                made[kernel::bsdf::kNodeFilm + 1U] = 0.0F;
            }
        }

        /** Adds a chiang_hair_bsdf's node, laid out as kernel::bsdf::kNodeHairRoughnessTT says. **/
        void haired(const Fibre & fibre, const OSL::Color3 & weight, std::uint32_t group) {
            const std::span<float> made = node(Node::Hair, group, weight);
            if (made.empty()) {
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
        void medium(std::uint32_t group, const OSL::Color3 & weight, const OSL::Color3 & albedo, const OSL::Color3 & extinction, float anisotropy, float ior) {
            const std::span<float> made = node(Node::Medium, group, weight);
            if (made.empty()) {
                return;
            }
            const OSL::Color3 held(std::clamp(albedo.x, 0.0F, 1.0F), std::clamp(albedo.y, 0.0F, 1.0F), std::clamp(albedo.z, 0.0F, 1.0F));
            const OSL::Color3 positive(std::fmax(extinction.x, 0.0F), std::fmax(extinction.y, 0.0F), std::fmax(extinction.z, 0.0F));
            written(made, kernel::bsdf::kNodeFirst, positive * (OSL::Color3(1.0F) - held));
            written(made, kernel::bsdf::kNodeSecond, positive * held);
            made[kernel::bsdf::kNodeRoughness] = anisotropy;
            made[kernel::bsdf::kNodeIor] = ior;
        }

        /**
         * The extinction of a medium_vdf: what leaves transmission_color of white light that
         * passes transmission_depth, or none at a depth of zero.
         **/
        static OSL::Color3 extinctionOf(const Medium & vdf) {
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
        static void written(std::span<float> node, std::uint32_t at, const V & value) {
            node[at] = value.x;
            node[at + 1U] = value.y;
            node[at + 2U] = value.z;
        }

        /** Whether a colour is black. **/
        static bool black(const OSL::Color3 & colour) {
            return !(colour.x > 0.0F) && !(colour.y > 0.0F) && !(colour.z > 0.0F);
        }

        std::span<float> out_;
        std::span<const char * const> labels_;
        std::uint32_t groups_ { 0 };
        float label_ { 0.0F };
    };
};

};  // namespace v3d::moya::osl::library::internal
