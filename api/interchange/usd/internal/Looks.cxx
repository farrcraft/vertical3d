/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Looks.h"

#include <api/interchange/figure/Look.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Opacity.h>
#include <api/interchange/Scene.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/materialx/Libraries.h>
#include <api/material/OpenPbr.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Node.h>
#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/shader.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Names.h"
#include "Network.h"
#include "Preview.h"
#include "Primvars.h"
#include "Textures.h"

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal {

namespace {

using v3d::material::Attribute;
using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Texture;
using v3d::material::Type;

constexpr const char* SRGB = "srgb_rec709_scene";
constexpr const char* LINEAR = "lin_rec709_scene";
/**
 * The primvar USD's tools take as a mesh's first UV set, which a texture that names none reads.
 **/
constexpr std::string_view FIRST_UV = "st";
/**
 * What the definition of each node that reads an attribute of a type starts with, and its input.
 **/
constexpr std::string_view READS_ATTRIBUTE = "ND_geompropvalue";
constexpr const char* ATTRIBUTE_NAME = "geomprop";
/**
 * The render context of the networks, and the input by which moya takes a surface as blended.
 **/
constexpr const char* NETWORKS = "mtlx";
constexpr const char* BLEND = "moya:blend";

};  // namespace

Looks::Looks(const Scene& scene, const MaterialTools& tools, Textures* textures) : scene_(scene), tools_(tools), textures_(textures) {
    primvars_.reserve(scene.meshes.size());
    for (const Mesh& mesh : scene.meshes) {
        primvars_.emplace_back(mesh);
    }
}

pxr::SdfPath Looks::pathOf(std::size_t material) const {
    return material < paths_.size() ? paths_[material] : pxr::SdfPath();
}

const std::vector<std::string>& Looks::notes() const noexcept {
    return notes_;
}

void Looks::note(const std::string& text) {
    if (!std::ranges::contains(notes_, text)) {
        notes_.push_back(text);
    }
}

void Looks::run(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& scope) {
    auto libraries = v3d::material::materialx::readLibraries(tools_.materialx);
    if (libraries) {
        libraries_ = std::move(*libraries);
    } else {
        note("the materials are written as UsdPreviewSurface alone, because MaterialX's libraries cannot be read: " + libraries.error().describe());
    }
    std::set<std::string> taken;
    for (std::size_t index = 0; index < scene_.materials.size(); index++) {
        const std::string name = untaken(identifierOf(scene_.materials[index].name, "material"), &taken);
        const pxr::SdfPath path = scope.AppendChild(pxr::TfToken(name));
        pxr::UsdShadeMaterial::Define(stage, path);
        paths_.push_back(path);
        const Material material = named(index);
        if (libraries_) {
            addNetwork(stage, path, held(material));
        }
        const auto look = std::ranges::find(scene_.looks, index, &figure::Look::material);
        if (look == scene_.looks.end()) {
            addPreview(stage, path, material);
            continue;
        }
        if (look->blended) {
            markBlended(stage, path);
        }
        addPreview(stage, path, look->preview);
    }
}

void Looks::changeEach(Material* material, const Change& change) {
    for (std::optional<v3d::material::Shader>* const shader : { &material->surface, &material->displacement, &material->volume }) {
        if (!shader->has_value()) {
            continue;
        }
        const bool open = (*shader)->definition == v3d::material::kOpenPbrSurface;
        for (auto& [name, input] : (*shader)->inputs) {
            const v3d::material::Parameter* const parameter = open ? v3d::material::openPbrInput(name) : nullptr;
            change(&input, parameter == nullptr ? std::nullopt : std::optional<Type>(parameter->type));
        }
    }
    for (auto& [name, node] : material->nodes) {
        for (auto& [input, value] : node.inputs) {
            change(&value, std::nullopt);
        }
    }
}

std::string Looks::primvarOf(const std::string& attribute, const std::vector<const Primvars*>& wearers, const std::string& material) {
    std::optional<std::string> found;
    for (const Primvars* const primvars : wearers) {
        const std::optional<std::string> name = primvars->of(attribute);
        if (found && name && *name != *found) {
            note(std::format("material {} reads {}, which is not the same primvar of every mesh that wears it, so only some show it", material, attribute));
        } else if (name) {
            found = name;
        }
    }
    return found.value_or(identifierOf(attribute, "primvar"));
}

Material Looks::named(std::size_t index) {
    Material material = scene_.materials[index];
    std::vector<const Primvars*> wearers;
    const auto worn = [index](const mesh::Slot& slot) { return slot.material == index; };
    for (std::size_t mesh = 0; mesh < scene_.meshes.size(); mesh++) {
        if (std::ranges::any_of(scene_.meshes[mesh].slots, worn)) {
            wearers.push_back(&primvars_[mesh]);
        }
    }
    const auto primvar = [&](const std::string& name) { return primvarOf(name, wearers, material.name); };
    changeEach(&material, [&primvar](Input* input, std::optional<Type> /*type*/) {
        if (Attribute* const attribute = std::get_if<Attribute>(input)) {
            attribute->name = primvar(attribute->name);
        } else if (Texture* const texture = std::get_if<Texture>(input); texture != nullptr && !texture->uvs.empty()) {
            const std::string name = primvar(texture->uvs);
            texture->uvs = name == FIRST_UV ? std::string() : name;
        }
    });
    for (auto& [name, node] : material.nodes) {
        const auto read = node.definition.starts_with(READS_ATTRIBUTE) ? node.inputs.find(ATTRIBUTE_NAME) : node.inputs.end();
        Constant* const constant = read == node.inputs.end() ? nullptr : std::get_if<Constant>(&read->second);
        if (std::string* const attribute = constant == nullptr ? nullptr : std::get_if<std::string>(&constant->value)) {
            *attribute = primvar(*attribute);
        }
    }
    return material;
}

Material Looks::held(Material material) {
    changeEach(&material, [this](Input* input, std::optional<Type> type) {
        if (Texture* const texture = std::get_if<Texture>(input); texture != nullptr && !texture->file.empty()) {
            // MaterialX reads a colour of no stated space as linear, and such an image is in sRGB
            if (texture->colourSpace.empty() && type == Type::Color3 && !texture->file.ends_with(".exr") && Textures::common(texture->file)) {
                texture->colourSpace = SRGB;
            }
            texture->file = textures_->place(texture->file, &texture->colourSpace);
            return;
        }
        Constant* const constant = std::get_if<Constant>(input);
        if (constant == nullptr) {
            return;
        }
        std::string* const file = std::get_if<std::string>(&constant->value);
        if (constant->type == Type::Filename && file != nullptr && !file->empty()) {
            *file = textures_->place(*file, &constant->colourSpace);
        }
        // one that names no space is in the working space, which a stage has no name for
        glm::vec3* const colour = std::get_if<glm::vec3>(&constant->value);
        if (constant->type == Type::Color3 && colour != nullptr && constant->colourSpace.empty() && tools_.convert) {
            if (const auto converted = tools_.convert(*colour, constant->colourSpace)) {
                *colour = *converted;
                constant->colourSpace = LINEAR;
            }
        }
    });
    return material;
}

void Looks::addNetwork(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const Material& material) {
    if (!material.surface && !material.displacement && !material.volume) {
        return;
    }
    Material plain = material;
    plainOpacity(&plain);
    const auto document = v3d::material::materialx::write({ plain }, libraries_);
    if (!document) {
        note("material " + material.name + "'s network is left out, because " + document.error().describe());
        return;
    }
    // a translation onto OpenPBR that MaterialX does not ship is written as the nodes it is made of
    const auto translation = [](const MaterialX::NodePtr& node) { return node->getCategory().ends_with("_to_open_pbr_surface"); };
    for (const MaterialX::NodeGraphPtr& graph : graphsOf(*document)) {
        graph->flattenSubgraphs(MaterialX::EMPTY_STRING, translation);
    }
    Network(stage, path).add(*document);
}

void Looks::markBlended(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path) {
    const pxr::UsdShadeMaterial material(stage->GetPrimAtPath(path));
    if (pxr::UsdShadeShader surface = material.ComputeSurfaceSource({ pxr::TfToken(NETWORKS) })) {
        surface.CreateInput(pxr::TfToken(BLEND), pxr::SdfValueTypeNames->Bool).Set(true);
    }
}

void Looks::addPreview(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const Material& material) {
    if (!material.surface) {
        return;
    }
    if (material.surface->definition == v3d::material::kOpenPbrSurface) {
        Preview(stage, path, material, tools_, textures_).run();
        return;
    }
    if (!libraries_) {
        note("material " + material.name + "'s surface is left out, because it is not OpenPBR Surface and MaterialX's libraries cannot be read");
        return;
    }
    const v3d::material::materialx::Read read = v3d::material::materialx::onOpenPbr({ material }, libraries_);
    if (!read.materials.empty()) {
        Preview(stage, path, read.materials.front(), tools_, textures_).run();
    }
}

};  // namespace v3d::interchange::usd::internal
