/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/material/internal/MediumRewrite.h>
#include <moya/libmoya/material/internal/Network.h>
#include <MaterialXCore/Node.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::material::internal {

/**
 * The most nodes a tree of MaterialX's BSDF nodes flattens into: as many as a shading point's
 * registers hold, after the count, up to the most a flattened tree holds.
 **/
inline constexpr std::uint32_t kMostTreeNodes = std::min((kernel::program::kRegisters - 1U) / kernel::bsdf::kNodeFloats, kernel::bsdf::kMostNodes);

/**
 * A surface node's tree of MaterialX's BSDF nodes, flattened into the registers a program gives,
 * laid out as kernel/bsdf/Nodes.h says, from the first. Each node of the tree becomes the node
 * that OSL's closure of the same name becomes in moya_osl, through MaterialX's own OSL
 * implementation of it:
 *
 * - **oren_nayar_diffuse_bsdf, burley_diffuse_bsdf and sheen_bsdf** become the node of their
 *   model, of their colour and roughness. **translucent_bsdf** is a translucent node of its
 *   colour. **subsurface_bsdf** is a subsurface node of its colour, its radius as the mean free
 *   path in each channel, and its anisotropy.
 * - **dielectric_bsdf** reflects by its tint, and transmits by it, as its scatter mode says. One
 *   that reflects alone is a specular reflection, and any other a dielectric. **conductor_bsdf**
 *   is a conductor of its index and extinction, which are not colours, so a colour space does not
 *   change them. Each reads its thin film.
 * - **generalized_schlick_bsdf** that reflects alone is a Schlick reflection of its color0,
 *   color90 and exponent. One that transmits is a dielectric whose index is the one whose
 *   reflectance at normal incidence is its color0's mean, reflecting white when its scatter mode
 *   reflects. Its color82 and thin film are not read, as MaterialX's OSL reads neither.
 * - **chiang_hair_bsdf** is a hair, of its parameters but its normal and curve direction.
 * - **layer** is a layer over its base. **mix** weighs its fg by its mix and its bg by one less,
 *   **add** adds its two, and **multiply** weighs its in1 by its in2.
 * - **layer over a VDF** is its top alone, and its VDF is the medium the top bounds. The first
 *   such layer's VDF is the tree's medium, and every later one is reported.
 *
 * A node's weight is the product of its own and those above it, which a program computes where
 * any of them varies. A normal or tangent not given is none, which is the shading point's own.
 * The distribution, retroreflection, energy compensation and sheen's mode are not read. A node of
 * any other definition is reported, and adds nothing, and so is each node past kMostTreeNodes.
 **/
class BsdfTree final {
 public:
    /** What fills some registers from a first: a value or a node's output, of a MaterialX type. **/
    struct Slot {
        std::uint32_t at { 0 };
        std::uint32_t width { 1 };
        std::string type;
        MediumRewrite::Source source;
    };

    /** @param material the name the tree's reports give its material **/
    BsdfTree(Network & network, std::string material);

    /** Flattens the tree under a BSDF node. **/
    void flatten(const MaterialX::NodePtr & bsdf);

    /** The registers the flattened tree takes: its count, then its nodes. **/
    std::uint32_t registers() const {
        return 1U + (nodes_ * kernel::bsdf::kNodeFloats);
    }

    /** What fills each register that is not zero. **/
    const std::vector<Slot> & slots() const {
        return slots_;
    }

    /**
     * The register of the index of the tree's first node that transmits, a dielectric, or nothing
     * when no node transmits.
     **/
    std::optional<std::uint32_t> transmits() const {
        return transmits_;
    }

    /** Whether the tree holds a subsurface node, whose walk a path may take below the surface. **/
    bool subsurfaces() const {
        return subsurfaces_;
    }

    /**
     * The VDF the tree's first layer over a VDF lays its top over, which is the medium the top
     * bounds, or null for none.
     **/
    const MaterialX::NodePtr & bounded() const {
        return bounded_;
    }

 private:
    /** A weight, of a float or a color3, or none for one. **/
    struct Weight {
        std::optional<MediumRewrite::Source> source;
        std::string type { "float" };
    };

    /** Adds the nodes of a BSDF node and every node under it, of a weight, in a group. **/
    void walk(const MaterialX::NodePtr & node, const Weight & weight, std::uint32_t group);

    /** Adds the node of a BSDF node that is not a layer, a mix, an add or a multiply. **/
    void leaf(const MaterialX::NodePtr & node, const Weight & weight, std::uint32_t group);

    /** Adds a microfacet node of a dielectric, a conductor or a Schlick reflection. **/
    void faceted(const MaterialX::NodePtr & node, const Weight & weight, std::uint32_t group);

    /**
     * Adds a node of a kind in a group, of a weight, and gives its first register, or nothing
     * when the tree is full.
     **/
    std::optional<std::uint32_t> added(kernel::bsdf::Node kind, std::uint32_t group, const Weight & weight);

    /** Fills registers from a first with what feeds a node's input, when anything does. **/
    void filled(std::uint32_t at, const MaterialX::NodePtr & node, const std::string & name, const std::string & type);

    /** Fills registers from a first with a source of a type. **/
    void filled(std::uint32_t at, const MediumRewrite::Source & source, const std::string & type);

    /** Fills some registers from a first, each with a number. **/
    void numbered(std::uint32_t at, float value, std::uint32_t count = 1U);

    /** The product of two weights. **/
    Weight product(const Weight & one, const Weight & other);

    /** One less a float. **/
    MediumRewrite::Source complement(const MediumRewrite::Source & mix);

    /** The index whose reflectance at normal incidence is a colour's mean. **/
    MediumRewrite::Source indexOf(const MediumRewrite::Source & colour);

    /** A new node of a definition the libraries hold. **/
    MaterialX::NodePtr made(const std::string & definition);

    Network & network_;
    std::string material_;
    std::vector<Slot> slots_;
    std::uint32_t nodes_ { 0 };
    std::uint32_t groups_ { 0 };
    std::optional<std::uint32_t> transmits_;
    bool subsurfaces_ { false };
    MaterialX::NodePtr bounded_;
};

};  // namespace v3d::moya::material::internal
