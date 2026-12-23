/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Imported.h"

#include <api/brep/Attributes.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Scene.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Output.h>
#include <api/material/Texture.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "EachInput.h"

namespace v3d::editor::scene::look {

namespace {

/** What MaterialX's nodes that read a primvar are called, and their input that names it. **/
constexpr std::string_view READER = "ND_geompropvalue";
constexpr std::string_view UV_READER = "ND_geompropvalue_vector2";
constexpr std::string_view NAMING = "geomprop";
/** The input of an image's node that gives it its place. **/
constexpr std::string_view PLACING = "texcoord";

using Wearers = std::vector<const v3d::interchange::Mesh*>;

/** The meshes with a slot that has a material. **/
Wearers wearing(const v3d::interchange::Scene& scene, std::size_t material) {
    Wearers found;
    for (const v3d::interchange::Mesh& mesh : scene.meshes) {
        const auto has = [material](const v3d::interchange::mesh::Slot& slot) { return slot.material == material; };
        if (std::ranges::any_of(mesh.slots, has)) {
            found.push_back(&mesh);
        }
    }
    return found;
}

/** Whether a mesh has an attribute of a name, of any kind. **/
bool holds(const v3d::interchange::Mesh& mesh, const std::string& name) {
    const auto named = [&name](const auto& attribute) { return attribute.name == name; };
    return std::ranges::any_of(mesh.uvs, named) || std::ranges::any_of(mesh.colors, named) ||
        std::ranges::any_of(mesh.others, [&named](const v3d::interchange::mesh::AnyAttribute& other) { return std::visit(named, other); });
}

/**
 * The layer of an imported mesh that a name in its file reads.
 *
 * @param uvs whether the name is read as UVs, so that a mesh without it gives its first set
 * @return the layer's name, or nothing when the mesh has none for it
 **/
std::optional<std::string> layerOf(const v3d::interchange::Mesh& mesh, const std::string& name, bool uvs) {
    if (!mesh.uvs.empty() && (mesh.uvs.front().name == name || (uvs && !holds(mesh, name)))) {
        return std::string(v3d::brep::Attributes::UV);
    }
    if (!mesh.colors.empty() && mesh.colors.front().name == name) {
        return std::string(v3d::brep::Attributes::COLOR);
    }
    return holds(mesh, name) ? std::optional<std::string>(name) : std::nullopt;
}

/**
 * The layer a name in a file reads on every mesh that wears its material, or the name itself when
 * none has a layer for it or they differ.
 **/
std::string layerOn(const Wearers& wearers, const std::string& name, bool uvs, std::set<std::string>* disputed) {
    std::set<std::string> layers;
    for (const v3d::interchange::Mesh* mesh : wearers) {
        if (std::optional<std::string> layer = layerOf(*mesh, name, uvs)) {
            layers.insert(std::move(*layer));
        }
    }
    if (layers.size() > 1) {
        disputed->insert(name);
    }
    return layers.size() == 1 ? *layers.begin() : name;
}

/**
 * Whether a scene document can hold an input: each number is finite, and a value is of its type.
 **/
bool storable(const v3d::material::Input& input) {
    if (std::holds_alternative<v3d::material::Output>(input)) {
        return true;
    }
    v3d::material::Material alone;
    alone.nodes["node"].inputs.emplace("input", input);
    return v3d::material::check(alone).empty();
}

/** Make an input read the layers of the meshes that wear its material. **/
void retarget(const Wearers& wearers, const std::string& definition, const std::string& name, v3d::material::Input* input, std::set<std::string>* disputed) {
    if (auto* const texture = std::get_if<v3d::material::Texture>(input)) {
        if (!texture->uvs.empty()) {
            texture->uvs = layerOn(wearers, texture->uvs, true, disputed);
            if (texture->uvs == v3d::brep::Attributes::UV) {
                texture->uvs.clear();
            }
        }
    } else if (auto* const attribute = std::get_if<v3d::material::Attribute>(input)) {
        attribute->name = layerOn(wearers, attribute->name, name == PLACING, disputed);
    } else if (auto* const constant = std::get_if<v3d::material::Constant>(input); constant != nullptr && name == NAMING && definition.starts_with(READER)) {
        if (auto* const text = std::get_if<std::string>(&constant->value)) {
            *text = layerOn(wearers, *text, definition == UV_READER, disputed);
        }
    }
}

};  // namespace

/**
 **/
std::vector<v3d::material::Material> importMaterials(const v3d::interchange::Scene& scene, std::vector<std::string>* notes) {
    std::vector<v3d::material::Material> made = scene.materials;
    for (std::size_t index = 0; index < made.size(); index++) {
        v3d::material::Material& material = made[index];
        material.id = v3d::material::Id::make();
        if (!material.surface && !material.volume) {
            material.surface = v3d::material::Material::make({}).surface;
        }
        const Wearers wearers = wearing(scene, index);
        std::set<std::string> disputed;
        eachInput(&material, [&](const std::string& definition, const std::string& name, v3d::material::Input* input) {
            if (!storable(*input)) {
                notes->push_back("material " + material.name + "'s input " + name + " has a value the editor cannot hold, and is left out");
                return false;
            }
            retarget(wearers, definition, name, input, &disputed);
            return true;
        });
        for (const std::string& name : disputed) {
            notes->push_back("material " + material.name + " reads the attribute " + name + ", which is not the same layer on every mesh that wears it, so only some show it");
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::look
