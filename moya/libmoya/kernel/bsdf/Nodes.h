/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::kernel::bsdf {

/**
 * How a tree of closures is laid out as floats, flattened into the nodes Flattened adds to a BSDF.
 * The first float is the count of nodes, and the nodes follow it, each of kNodeFloats floats.
 *
 * A node is a closure or a layer, and lies in a group. Group 0 is the tree's root. A layer makes
 * two groups, its top and its base, numbered after every group made before it. Each node's weight
 * is the product of the weights above it within its group. A node of the root holds the whole
 * product, and a node of a layer's top or base holds the product below that layer. A layer comes
 * before every node of its top and its base.
 *
 * Every direction is in world space, and every colour is in ACEScg. A node's last float is its
 * label, as kNodeLabel says.
 **/

/** The most nodes a flattened tree holds. **/
inline constexpr std::uint32_t kMostNodes = 16;

/** The floats of one node. **/
inline constexpr std::uint32_t kNodeFloats = 27;

/** The floats of a flattened tree: its count of nodes, then its nodes. **/
inline constexpr std::uint32_t kFlattenedFloats = 1 + (kMostNodes * kNodeFloats);

/** The most groups a tree's nodes lie in: the root, and a top and a base for each layer. **/
inline constexpr std::uint32_t kMostGroups = 1 + (2 * kMostNodes);

/**
 * What a node is, as its first float holds it.
 *
 * - **Diffuse** is Lambert's reflection of its albedo, and **Translucent** the same lobe through
 *   the surface.
 * - **OrenNayar**, **Burley** and **Sheen** reflect their albedo, by their roughness. Sheen is
 *   OpenPBR's fuzz.
 * - **Specular** is a dielectric's reflection alone, tinted by its first colour, at its index.
 * - **Dielectric** reflects, tinted by its first colour, and transmits, tinted by its second, at
 *   its index.
 * - **Conductor** is a metal of the complex index whose real part is its first colour and whose
 *   imaginary part is its second.
 * - **Schlick** is a reflection tinted by its first colour, by the generalised Schlick factor of
 *   its second colour at normal incidence, its third at grazing, and the exponent its index holds.
 * - **Mirror** reflects perfectly, and **Transparent** passes light straight through.
 * - **Hair** is a fibre of Chiang's model, as kNodeHairRoughnessTT says.
 * - **Holdout** is a matte, which scatters nothing. Its weight is the share of the point that is
 *   cut from the pixel's colour and alpha.
 * - **Emission** is light the surface sends out, which scatters nothing. Its weight times its first
 *   colour is the radiance it emits, in ACEScg.
 * - **Medium** is the medium the surface encloses, which scatters nothing at the surface. Its
 *   weight times its first colour is the medium's absorption, and its weight times its second its
 *   scattering, each over a unit of length. The first float of its roughness holds the
 *   scattering's anisotropy, and its index the medium's index of refraction, or zero for none.
 * - **Subsurface** is a walk below the surface. Light enters through Lambert's lobe and walks the
 *   medium these give: its first colour, the subsurface's colour, its second, the mean free path in
 *   each channel, and the first float of its roughness, the anisotropy. On a thin wall it is
 *   Lambert's reflection of its first colour.
 * - **Layer** lies over the nodes of its base, as kNodeTop names it.
 **/
enum class Node : std::uint8_t {
    Diffuse,
    Translucent,
    OrenNayar,
    Burley,
    Sheen,
    Specular,
    Dielectric,
    Conductor,
    Schlick,
    Mirror,
    Transparent,
    Hair,
    Holdout,
    Emission,
    Medium,
    Subsurface,
    Layer
};

/** How many kinds of node there are. **/
inline constexpr std::uint32_t kNodeKinds = static_cast<std::uint32_t>(Node::Layer) + 1U;

/** The float that holds a node's kind. **/
inline constexpr std::uint32_t kNodeKind = 0;

/** The float that holds the group a node lies in. **/
inline constexpr std::uint32_t kNodeGroup = 1;

/** The first of a node's weight's three floats. **/
inline constexpr std::uint32_t kNodeWeight = 2;

/** The first of the three floats of a closure's normal. **/
inline constexpr std::uint32_t kNodeNormal = 5;

/** The first of the three floats of a closure's tangent, which none given leaves zero. **/
inline constexpr std::uint32_t kNodeTangent = 8;

/** The first of the three floats of each of a closure's colours. **/
inline constexpr std::uint32_t kNodeFirst = 11;
inline constexpr std::uint32_t kNodeSecond = 14;
inline constexpr std::uint32_t kNodeThird = 17;

/**
 * The two floats of a closure's roughness: a microfacet lobe's GGX alphas along its tangent and
 * its bitangent, or a diffuse or sheen lobe's roughness in the first.
 **/
inline constexpr std::uint32_t kNodeRoughness = 20;

/** The float of a closure's index of refraction, or a Schlick reflection's exponent. **/
inline constexpr std::uint32_t kNodeIor = 22;

/** The float of the group a layer's top makes. Its base makes the group after it. **/
inline constexpr std::uint32_t kNodeTop = 23;

/**
 * The two floats of a thin film over a specular reflection or a conductor: its thickness in
 * nanometres, and its index. A film of no thickness is no film.
 **/
inline constexpr std::uint32_t kNodeFilm = 24;

/**
 * The float of a closure's label: one more than its place among the render's labels, or zero for
 * none. A closure whose label the render's labels do not hold holds none.
 **/
inline constexpr std::uint32_t kNodeLabel = 26;

/**
 * The floats of a hair's node that are not a closure's. A hair runs along its curve, so its node
 * reads no normal or tangent. It holds TT's and TRT's roughness and the cuticle angle in their
 * place, and its absorption in place of a layer's top and a film. Its three colours are the tints
 * of R, TT and TRT, its index the fibre's, and its roughness R's. Each roughness is a lobe's
 * longitudinal variance then its azimuthal scale, and the absorption a coefficient in each
 * channel over the fibre's radius, as surface::Hair holds them.
 **/
inline constexpr std::uint32_t kNodeHairRoughnessTT = 5;
inline constexpr std::uint32_t kNodeHairRoughnessTRT = 7;
inline constexpr std::uint32_t kNodeHairCuticle = 9;
inline constexpr std::uint32_t kNodeHairAbsorption = 23;

};  // namespace v3d::moya::kernel::bsdf
