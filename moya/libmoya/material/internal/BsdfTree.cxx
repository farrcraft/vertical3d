/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/internal/BsdfTree.h>

#include <moya/libmoya/kernel/bsdf/Nodes.h>
#include <moya/libmoya/material/internal/MediumRewrite.h>
#include <moya/libmoya/material/internal/Network.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Node.h>
#include <MaterialXCore/Value.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace v3d::moya::material::internal {

namespace {

namespace mx = MaterialX;
namespace bsdf = kernel::bsdf;
using Source = MediumRewrite::Source;

constexpr const char * kLayer = "ND_layer_bsdf";
constexpr const char * kLayerOverVolume = "ND_layer_vdf";
constexpr const char * kMix = "ND_mix_bsdf";
constexpr const char * kAdd = "ND_add_bsdf";
constexpr const char * kScaledByColour = "ND_multiply_bsdfC";
constexpr const char * kScaledByFloat = "ND_multiply_bsdfF";

/** A source of a node's only output. **/
Source fromNode(const mx::NodePtr & node) {
    return Source { .node = node, .output = {}, .value = {}, .space = {} };
}

/** A source of a value written as MaterialX writes it, in no colour space. **/
Source fromValue(const std::string & value) {
    return Source { .node = nullptr, .output = {}, .value = value, .space = {} };
}

/** The float a source of a constant float holds, or nothing for any other. **/
std::optional<float> floatOf(const Source & source) {
    if (source.node) {
        return std::nullopt;
    }
    const mx::ValuePtr value = mx::Value::createValueFromStrings(source.value, "float");
    return value && value->isA<float>() ? std::optional<float>(value->asA<float>()) : std::nullopt;
}

/** The registers a MaterialX type takes. **/
std::uint32_t widthOf(const std::string & type) {
    if (type == "vector2") {
        return 2U;
    }
    return type == "color3" || type == "vector3" ? 3U : 1U;
}

/** The text a uniform string input of a node holds, or its definition's. **/
std::string textOf(const mx::NodePtr & node, const std::string & name) {
    const mx::ValuePtr value = node->getInputValue(name);
    return value && value->isA<std::string>() ? value->asA<std::string>() : std::string();
}

};  // namespace

BsdfTree::BsdfTree(Network & network, std::string material) : network_(network), material_(std::move(material)) {
}

void BsdfTree::flatten(const mx::NodePtr & bsdf) {
    walk(bsdf, Weight {}, 0U);
    numbered(0U, static_cast<float>(nodes_));
}

void BsdfTree::walk(const mx::NodePtr & node, const Weight & weight, std::uint32_t group) {
    if (!node) {
        return;
    }
    const std::string definition = node->getNodeDefString();
    if (definition == kLayer) {
        const std::optional<std::uint32_t> at = added(bsdf::Node::Layer, group, weight);
        if (!at) {
            return;
        }
        const std::uint32_t top = ++groups_;
        const std::uint32_t base = ++groups_;
        numbered(*at + bsdf::kNodeTop, static_cast<float>(top));
        walk(MediumRewrite::connected(node, "top"), Weight {}, top);
        walk(MediumRewrite::connected(node, "base"), Weight {}, base);
        return;
    }
    if (definition == kLayerOverVolume) {
        const mx::NodePtr medium = MediumRewrite::connected(node, "base");
        if (medium && bounded_) {
            network_.report("material " + material_ + "'s BSDF lays more than one layer over a VDF, so only the first bounds a medium");
        } else if (medium) {
            bounded_ = medium;
        }
        walk(MediumRewrite::connected(node, "top"), weight, group);
        return;
    }
    if (definition == kMix) {
        const Source mix = MediumRewrite::sourceOf(node, "mix").value_or(fromValue("0"));
        walk(MediumRewrite::connected(node, "fg"), product(weight, Weight { .source = mix, .type = "float" }), group);
        walk(MediumRewrite::connected(node, "bg"), product(weight, Weight { .source = complement(mix), .type = "float" }), group);
        return;
    }
    if (definition == kAdd) {
        walk(MediumRewrite::connected(node, "in1"), weight, group);
        walk(MediumRewrite::connected(node, "in2"), weight, group);
        return;
    }
    if (definition == kScaledByColour || definition == kScaledByFloat) {
        const Weight scale { .source = MediumRewrite::sourceOf(node, "in2"), .type = definition == kScaledByColour ? "color3" : "float" };
        walk(MediumRewrite::connected(node, "in1"), product(weight, scale), group);
        return;
    }
    leaf(node, weight, group);
}

void BsdfTree::leaf(const mx::NodePtr & node, const Weight & weight, std::uint32_t group) {
    const std::string definition = node->getNodeDefString();
    const Weight own = product(weight, Weight { .source = MediumRewrite::sourceOf(node, "weight"), .type = "float" });
    if (definition == "ND_oren_nayar_diffuse_bsdf" || definition == "ND_burley_diffuse_bsdf" || definition == "ND_sheen_bsdf") {
        bsdf::Node kind = bsdf::Node::Sheen;
        if (definition != "ND_sheen_bsdf") {
            kind = definition == "ND_oren_nayar_diffuse_bsdf" ? bsdf::Node::OrenNayar : bsdf::Node::Burley;
        }
        if (const std::optional<std::uint32_t> at = added(kind, group, own)) {
            filled(*at + bsdf::kNodeNormal, node, "normal", "vector3");
            filled(*at + bsdf::kNodeFirst, node, "color", "color3");
            filled(*at + bsdf::kNodeRoughness, node, "roughness", "float");
        }
        return;
    }
    if (definition == "ND_translucent_bsdf") {
        if (const std::optional<std::uint32_t> at = added(bsdf::Node::Translucent, group, own)) {
            filled(*at + bsdf::kNodeNormal, node, "normal", "vector3");
            filled(*at + bsdf::kNodeFirst, node, "color", "color3");
        }
        return;
    }
    if (definition == "ND_subsurface_bsdf") {
        if (const std::optional<std::uint32_t> at = added(bsdf::Node::Subsurface, group, own)) {
            subsurfaces_ = true;
            filled(*at + bsdf::kNodeNormal, node, "normal", "vector3");
            filled(*at + bsdf::kNodeFirst, node, "color", "color3");
            filled(*at + bsdf::kNodeSecond, node, "radius", "color3");
            filled(*at + bsdf::kNodeRoughness, node, "anisotropy", "float");
        }
        return;
    }
    if (definition == "ND_chiang_hair_bsdf") {
        if (const std::optional<std::uint32_t> at = added(bsdf::Node::Hair, group, weight)) {
            filled(*at + bsdf::kNodeFirst, node, "tint_R", "color3");
            filled(*at + bsdf::kNodeSecond, node, "tint_TT", "color3");
            filled(*at + bsdf::kNodeThird, node, "tint_TRT", "color3");
            filled(*at + bsdf::kNodeIor, node, "ior", "float");
            filled(*at + bsdf::kNodeRoughness, node, "roughness_R", "vector2");
            filled(*at + bsdf::kNodeHairRoughnessTT, node, "roughness_TT", "vector2");
            filled(*at + bsdf::kNodeHairRoughnessTRT, node, "roughness_TRT", "vector2");
            filled(*at + bsdf::kNodeHairCuticle, node, "cuticle_angle", "float");
            filled(*at + bsdf::kNodeHairAbsorption, node, "absorption_coefficient", "vector3");
        }
        return;
    }
    if (definition == "ND_dielectric_bsdf" || definition == "ND_conductor_bsdf" || definition == "ND_generalized_schlick_bsdf") {
        faceted(node, own, group);
        return;
    }
    network_.report("material " + material_ + "'s BSDF node " + node->getName() + " is " + definition + ", which moya does not render, so it adds nothing");
}

void BsdfTree::faceted(const mx::NodePtr & node, const Weight & weight, std::uint32_t group) {
    const std::string definition = node->getNodeDefString();
    const std::string mode = textOf(node, "scatter_mode");
    const bool reflects = mode != "T";
    const bool transmits = definition != "ND_conductor_bsdf" && (mode == "T" || mode == "RT");
    const bool schlick = definition == "ND_generalized_schlick_bsdf";
    bsdf::Node kind = transmits ? bsdf::Node::Dielectric : bsdf::Node::Specular;
    if (definition == "ND_conductor_bsdf") {
        kind = bsdf::Node::Conductor;
    } else if (schlick && !transmits) {
        kind = bsdf::Node::Schlick;
    }
    const std::optional<std::uint32_t> at = added(kind, group, weight);
    if (!at) {
        return;
    }
    if (kind == bsdf::Node::Dielectric && !transmits_) {
        transmits_ = *at + bsdf::kNodeIor;
    }
    filled(*at + bsdf::kNodeNormal, node, "normal", "vector3");
    filled(*at + bsdf::kNodeTangent, node, "tangent", "vector3");
    filled(*at + bsdf::kNodeRoughness, node, "roughness", "vector2");
    if (kind == bsdf::Node::Conductor) {
        filled(*at + bsdf::kNodeFirst, node, "ior", "vector3");
        filled(*at + bsdf::kNodeSecond, node, "extinction", "vector3");
    } else if (kind == bsdf::Node::Schlick) {
        numbered(*at + bsdf::kNodeFirst, 1.0F, 3U);
        filled(*at + bsdf::kNodeSecond, node, "color0", "color3");
        filled(*at + bsdf::kNodeThird, node, "color90", "color3");
        filled(*at + bsdf::kNodeIor, node, "exponent", "float");
        return;
    } else if (schlick) {
        if (reflects) {
            numbered(*at + bsdf::kNodeFirst, 1.0F, 3U);
        }
        numbered(*at + bsdf::kNodeSecond, 1.0F, 3U);
        if (const std::optional<Source> colour = MediumRewrite::sourceOf(node, "color0")) {
            filled(*at + bsdf::kNodeIor, indexOf(*colour), "float");
        }
        return;
    } else {
        if (reflects) {
            filled(*at + bsdf::kNodeFirst, node, "tint", "color3");
        }
        if (transmits) {
            filled(*at + bsdf::kNodeSecond, node, "tint", "color3");
        }
        filled(*at + bsdf::kNodeIor, node, "ior", "float");
    }
    filled(*at + bsdf::kNodeFilm, node, "thinfilm_thickness", "float");
    filled(*at + bsdf::kNodeFilm + 1U, node, "thinfilm_ior", "float");
}

std::optional<std::uint32_t> BsdfTree::added(bsdf::Node kind, std::uint32_t group, const Weight & weight) {
    if (nodes_ >= kMostTreeNodes) {
        network_.report("material " + material_ + "'s BSDF holds more than " + std::to_string(kMostTreeNodes) + " nodes, so the later ones add nothing");
        return std::nullopt;
    }
    const std::uint32_t at = 1U + (nodes_ * bsdf::kNodeFloats);
    ++nodes_;
    numbered(at + bsdf::kNodeKind, static_cast<float>(kind));
    numbered(at + bsdf::kNodeGroup, static_cast<float>(group));
    if (!weight.source) {
        numbered(at + bsdf::kNodeWeight, 1.0F, 3U);
    } else if (weight.type == "color3") {
        filled(at + bsdf::kNodeWeight, *weight.source, "color3");
    } else {
        for (std::uint32_t i = 0; i < 3U; ++i) {
            filled(at + bsdf::kNodeWeight + i, *weight.source, "float");
        }
    }
    return at;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the input's name, then its type
void BsdfTree::filled(std::uint32_t at, const mx::NodePtr & node, const std::string & name, const std::string & type) {
    if (const std::optional<Source> source = MediumRewrite::sourceOf(node, name)) {
        filled(at, *source, type);
    }
}

void BsdfTree::filled(std::uint32_t at, const Source & source, const std::string & type) {
    slots_.push_back(Slot { .at = at, .width = widthOf(type), .type = type, .source = source });
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the first register, then how many
void BsdfTree::numbered(std::uint32_t at, float value, std::uint32_t count) {
    for (std::uint32_t i = 0; i < count; ++i) {
        filled(at + i, fromValue(mx::toValueString(value)), "float");
    }
}

BsdfTree::Weight BsdfTree::product(const Weight & one, const Weight & other) {
    if (!one.source || !other.source) {
        return one.source ? one : other;
    }
    const std::optional<float> first = floatOf(*one.source);
    const std::optional<float> second = floatOf(*other.source);
    if (one.type == "float" && other.type == "float" && first && second) {
        return Weight { .source = fromValue(mx::toValueString(*first * *second)), .type = "float" };
    }
    const bool coloured = one.type == "color3" || other.type == "color3";
    const Weight & colour = one.type == "color3" ? one : other;
    const Weight & scale = one.type == "color3" ? other : one;
    std::string definition = "ND_multiply_float";
    if (coloured) {
        definition = scale.type == "color3" ? "ND_multiply_color3" : "ND_multiply_color3FA";
    }
    const mx::NodePtr multiplied = made(definition);
    MediumRewrite::feed(multiplied, "in1", colour.type, *colour.source);
    MediumRewrite::feed(multiplied, "in2", scale.type, *scale.source);
    return Weight { .source = fromNode(multiplied), .type = coloured ? "color3" : "float" };
}

Source BsdfTree::complement(const Source & mix) {
    if (const std::optional<float> value = floatOf(mix)) {
        return fromValue(mx::toValueString(1.0F - *value));
    }
    const mx::NodePtr less = made("ND_subtract_float");
    MediumRewrite::feed(less, "in1", "float", fromValue("1"));
    MediumRewrite::feed(less, "in2", "float", mix);
    return fromNode(less);
}

Source BsdfTree::indexOf(const Source & colour) {
    // moya_osl's index: the root r of the mean held to [0, 0.9999] gives (1 + r) / (1 - r)
    const mx::NodePtr converted = made("ND_convert_color3_vector3");
    MediumRewrite::feed(converted, "in", "color3", colour);
    const mx::NodePtr mean = made("ND_dotproduct_vector3");
    MediumRewrite::feed(mean, "in1", "vector3", fromNode(converted));
    const float third = 1.0F / 3.0F;
    MediumRewrite::feed(mean, "in2", "vector3", fromValue(mx::toValueString(mx::Vector3(third, third, third))));
    const mx::NodePtr held = made("ND_clamp_float");
    MediumRewrite::feed(held, "in", "float", fromNode(mean));
    MediumRewrite::feed(held, "low", "float", fromValue("0"));
    MediumRewrite::feed(held, "high", "float", fromValue("0.9999"));
    const mx::NodePtr root = made("ND_sqrt_float");
    MediumRewrite::feed(root, "in", "float", fromNode(held));
    const mx::NodePtr above = made("ND_add_float");
    MediumRewrite::feed(above, "in1", "float", fromValue("1"));
    MediumRewrite::feed(above, "in2", "float", fromNode(root));
    const mx::NodePtr below = made("ND_subtract_float");
    MediumRewrite::feed(below, "in1", "float", fromValue("1"));
    MediumRewrite::feed(below, "in2", "float", fromNode(root));
    const mx::NodePtr index = made("ND_divide_float");
    MediumRewrite::feed(index, "in1", "float", fromNode(above));
    MediumRewrite::feed(index, "in2", "float", fromNode(below));
    return fromNode(index);
}

mx::NodePtr BsdfTree::made(const std::string & definition) {
    const mx::NodeDefPtr def = network_.document->getDataLibrary()->getNodeDef(definition);
    return network_.document->addNodeInstance(def, network_.document->createValidChildName("bsdf_" + def->getNodeString()));
}

};  // namespace v3d::moya::material::internal
