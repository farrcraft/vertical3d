/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layers.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>

namespace v3d::editor::render {

namespace {

/** What MaterialX's nodes that read a primvar are called, and their input that names it. **/
constexpr std::string_view READER = "ND_geompropvalue";
constexpr const char* NAMING = "geomprop";

/** Whether a letter may be in the name of a RIB parameter, whatever the locale. **/
bool plain(char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_' || letter == '.' ||
        letter == ':';
}

/**
 * Whether a renderer gives a name a meaning of its own: RI's primitive variables, moya's, and the
 * parameters of moya's mesh. st1 and on are MaterialX's further texture coordinates.
 **/
bool meant(const std::string& name) {
    static const std::set<std::string> names{ "P", "Pw", "Pz", "N", "Ng", "Cs", "Os", "s", "t", "st", "tangent", "slot", "points", "vertices", "indices", "width",
        "constantwidth" };
    const bool further = name.starts_with("st") && std::ranges::all_of(name.substr(2), [](char letter) { return letter >= '0' && letter <= '9'; });
    return further || names.contains(name);
}

/** Give each name of a mesh attribute that some inputs hold to a function, which may change it. **/
void eachName(std::map<std::string, v3d::material::Input>* inputs, const std::function<void(std::string*)>& name) {
    for (auto& [input, feeding] : *inputs) {
        if (auto* const attribute = std::get_if<v3d::material::Attribute>(&feeding)) {
            name(&attribute->name);
        } else if (auto* const texture = std::get_if<v3d::material::Texture>(&feeding); texture != nullptr && !texture->uvs.empty()) {
            name(&texture->uvs);
        }
    }
}

/** Give each name of a mesh attribute that a material holds to a function, which may change it. **/
void eachName(v3d::material::Material* material, const std::function<void(std::string*)>& name) {
    for (std::optional<v3d::material::Shader>* const terminal : { &material->surface, &material->displacement, &material->volume }) {
        if (terminal->has_value()) {
            eachName(&(*terminal)->inputs, name);
        }
    }
    for (auto& [called, node] : material->nodes) {
        eachName(&node.inputs, name);
        const auto naming = node.inputs.find(NAMING);
        if (naming == node.inputs.end() || !node.definition.starts_with(READER)) {
            continue;
        }
        if (auto* const constant = std::get_if<v3d::material::Constant>(&naming->second)) {
            if (auto* const text = std::get_if<std::string>(&constant->value)) {
                name(text);
            }
        }
    }
}

};  // namespace

std::string layerPrimvar(const std::string& attribute) {
    if (!meant(attribute) && std::ranges::all_of(attribute, plain)) {
        return attribute;
    }
    constexpr std::string_view digits = "0123456789abcdef";
    std::string made = "layer_";
    for (const char letter : attribute) {
        if (plain(letter)) {
            made += letter;
            continue;
        }
        const auto byte = static_cast<unsigned char>(letter);
        made += '_';
        made += digits[byte / digits.size()];
        made += digits[byte % digits.size()];
    }
    return made;
}

std::set<std::string> layersRead(const v3d::material::Material& material) {
    std::set<std::string> names;
    v3d::material::Material copy = material;
    eachName(&copy, [&names](std::string* name) { names.insert(*name); });
    return names;
}

v3d::material::Material readingPrimvars(const v3d::material::Material& material) {
    v3d::material::Material made = material;
    eachName(&made, [](std::string* name) { *name = layerPrimvar(*name); });
    return made;
}

};  // namespace v3d::editor::render
