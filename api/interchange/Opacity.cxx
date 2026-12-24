/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Opacity.h"

#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Type.h>

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace v3d::interchange {

namespace {

using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Node;

constexpr const char* OPACITY = "geometry_opacity";

/** MaterialX's node that gives WITHIN where ALPHA is at least CUTOFF, and OUTSIDE elsewhere. **/
constexpr const char* MASK = "ND_ifgreatereq_float";
constexpr const char* ALPHA = "value1";
constexpr const char* CUTOFF = "value2";
constexpr const char* WITHIN = "in1";
constexpr const char* OUTSIDE = "in2";

constexpr std::string_view FROM_USD = "ND_UsdPreviewSurface_to_open_pbr_surface";

/** glTF's alpha modes, as MaterialX's definition of its material numbers them. **/
constexpr int OPAQUE_MODE = 0;
constexpr int MASK_MODE = 1;
/** The cutoff glTF gives a mask that sets none. **/
constexpr float HALF = 0.5F;

/** The value a constant input of a pattern node has, or another when it has none. **/
template <typename T>
T valueOr(const Node& node, const std::string& name, T other) {
    const auto found = node.inputs.find(name);
    const Constant* const constant = found == node.inputs.end() ? nullptr : std::get_if<Constant>(&found->second);
    const T* const value = constant == nullptr ? nullptr : std::get_if<T>(&constant->value);
    return value == nullptr ? other : *value;
}

/** An input among a node's or a shader's, or none. **/
template <typename Inputs>
std::optional<Input> inputOf(const Inputs& inputs, const std::string& name) {
    const auto found = inputs.find(name);
    return found == inputs.end() ? std::nullopt : std::optional<Input>(found->second);
}

/** The node that makes a mask of an alpha, or null for an opacity that is none. **/
const Node* maskOf(const v3d::material::Material& material) {
    const std::optional<Input> given = material.surface ? inputOf(material.surface->inputs, OPACITY) : std::nullopt;
    const auto* const output = given ? std::get_if<v3d::material::Output>(&*given) : nullptr;
    const auto node = output == nullptr ? material.nodes.end() : material.nodes.find(output->node);
    if (node == material.nodes.end() || node->second.definition != MASK) {
        return nullptr;
    }
    const std::optional<Input> cutoff = inputOf(node->second.inputs, CUTOFF);
    const bool mask = cutoff && std::holds_alternative<Constant>(*cutoff) && valueOr(node->second, WITHIN, 0.0F) == 1.0F && valueOr(node->second, OUTSIDE, 0.0F) == 0.0F;
    return mask ? &node->second : nullptr;
}

/** Whether an input of a material reads a node. **/
bool reads(const v3d::material::Material& material, const std::string& node) {
    const auto from = [&node](const auto& input) {
        const auto* const output = std::get_if<v3d::material::Output>(&input.second);
        return output != nullptr && output->node == node;
    };
    for (const auto& shader : { material.surface, material.displacement, material.volume }) {
        if (shader && std::ranges::any_of(shader->inputs, from)) {
            return true;
        }
    }
    return std::ranges::any_of(material.nodes, [&from](const auto& each) { return std::ranges::any_of(each.second.inputs, from); });
}

};  // namespace

const Node* translationOf(const v3d::material::Material& material, const std::string& input) {
    if (!material.surface) {
        return nullptr;
    }
    const auto found = material.surface->inputs.find(input);
    const auto* const output = found == material.surface->inputs.end() ? nullptr : std::get_if<v3d::material::Output>(&found->second);
    if (output == nullptr || output->output != input + "_out") {
        return nullptr;
    }
    const auto node = material.nodes.find(output->node);
    const bool known = node != material.nodes.end() && (node->second.definition == FROM_GLTF || node->second.definition == FROM_USD);
    return known ? &node->second : nullptr;
}

Opacity opacityOf(const v3d::material::Material& material) {
    const std::string name = OPACITY;
    const Node* const node = translationOf(material, name);
    if (node == nullptr) {
        if (const Node* const compared = maskOf(material)) {
            return { .alpha = inputOf(compared->inputs, ALPHA), .cutoff = valueOr(*compared, CUTOFF, HALF) };
        }
        return { .alpha = material.surface ? inputOf(material.surface->inputs, name) : std::nullopt };
    }
    if (node->definition != FROM_GLTF) {
        const float threshold = valueOr(*node, "opacityThreshold", 0.0F);
        return { .alpha = inputOf(node->inputs, "opacity"), .cutoff = threshold > 0.0F ? std::optional<float>(threshold) : std::nullopt };
    }
    const int mode = valueOr(*node, "alpha_mode", OPAQUE_MODE);
    if (mode == OPAQUE_MODE) {
        return {};
    }
    return { .alpha = inputOf(node->inputs, "alpha"),
        .cutoff = mode == MASK_MODE ? std::optional<float>(valueOr(*node, "alpha_cutoff", HALF)) : std::nullopt };
}

void plainOpacity(v3d::material::Material* material) {
    if (!material->surface || translationOf(*material, OPACITY) == nullptr) {
        return;
    }
    Input& opacity = material->surface->inputs.at(OPACITY);
    const std::string translation = std::get<v3d::material::Output>(opacity).node;
    const Opacity held = opacityOf(*material);
    const auto number = [](float value) { return Constant{ .type = v3d::material::Type::Float, .value = value, .colourSpace = {} }; };
    const Input alpha = held.alpha.value_or(number(1.0F));
    if (held.cutoff) {
        std::string name = "mask";
        for (int suffix = 1; material->nodes.contains(name); suffix++) {
            name = "mask_" + std::to_string(suffix);
        }
        material->nodes.emplace(name,
            Node{ .definition = MASK, .inputs = { { ALPHA, alpha }, { CUTOFF, number(*held.cutoff) }, { WITHIN, number(1.0F) }, { OUTSIDE, number(0.0F) } } });
        opacity = v3d::material::Output{ .node = name, .output = {} };
    } else {
        opacity = alpha;
    }
    if (!reads(*material, translation)) {
        material->nodes.erase(translation);
    }
}

};  // namespace v3d::interchange
