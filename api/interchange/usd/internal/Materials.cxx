/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Materials.h"

#include <api/interchange/Image.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Slot.h>
#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/Node.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/tf/type.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/ar/asset.h>
#include <pxr/usd/ar/packageUtils.h>
#include <pxr/usd/ar/resolvedPath.h>
#include <pxr/usd/ar/resolver.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/layerUtils.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/primSpec.h>
#include <pxr/usd/sdf/propertySpec.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/sdf/valueTypeName.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/colorSpaceAPI.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primFlags.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/subset.h>
#include <pxr/usd/usdShade/input.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/materialBindingAPI.h>
#include <pxr/usd/usdShade/output.h>
#include <pxr/usd/usdShade/shader.h>
#include <pxr/usd/usdShade/tokens.h>
#include <pxr/usd/usdShade/types.h>
#include <pxr/usd/usdShade/udimUtils.h>
#include <pxr/usd/usdShade/utils.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal {

namespace {

using v3d::material::Constant;
using v3d::material::Input;
using v3d::material::Material;
using v3d::material::Shader;
using v3d::material::Texture;
using v3d::material::Type;

/** The render context of a network of MaterialX's definitions. **/
constexpr const char* MATERIALX = "mtlx";
/** What the name of an input that moya alone reads starts with. **/
constexpr std::string_view MOYA = "moya:";
/** What the name of each of MaterialX's definitions starts with. **/
constexpr std::string_view DEFINITION = "ND_";
constexpr std::string_view PREVIEW = "UsdPreviewSurface";
constexpr const char* PREVIEW_DEFINITION = "ND_UsdPreviewSurface_surfaceshader";
constexpr const char* DISPLACEMENT_DEFINITION = "ND_displacement_float";
/** The space of a colour that names none. **/
constexpr const char* LINEAR = "lin_rec709_scene";
/** The primvar USD's tools take as a mesh's first UV set. **/
constexpr std::string_view FIRST_UV = "st";

std::string identifierOf(const pxr::UsdShadeShader& node) {
    pxr::TfToken id;
    return node && node.GetShaderId(&id) ? id.GetString() : std::string();
}

/**
 * MaterialX's definition of a node that is a terminal of a material, or empty when it has none.
 **/
std::string definitionOf(const pxr::UsdShadeShader& node) {
    const std::string id = identifierOf(node);
    if (id == PREVIEW) {
        return PREVIEW_DEFINITION;
    }
    return id.starts_with(DEFINITION) ? id : std::string();
}

pxr::TfTokenVector contexts() {
    return { pxr::TfToken(MATERIALX), pxr::UsdShadeTokens->universalRenderContext };
}

};  // namespace

Materials::Materials(pxr::UsdStageRefPtr stage, pxr::UsdTimeCode rest) : stage_(std::move(stage)), rest_(rest) {
}

std::vector<Material>& Materials::materials() {
    return materials_;
}

std::vector<Image>& Materials::images() {
    return images_;
}

const std::vector<std::string>& Materials::notes() const {
    return notes_;
}

void Materials::note(const std::string& what) {
    std::string line = "material " + building_.name + what;
    if (!std::ranges::contains(notes_, line)) {
        notes_.push_back(std::move(line));
    }
}

pxr::SdfPath Materials::pathOf(const pxr::UsdPrim& prim) const {
    const pxr::UsdPrim own = prim.IsInstanceProxy() ? prim.GetPrimInPrototype() : prim;
    for (const pxr::SdfPrimSpecHandle& spec : own.GetPrimStack()) {
        if (!spec->GetProperties().empty() || !spec->GetNameChildren().empty()) {
            // every opinion before this one adds nothing, so the material is the one it was
            // written as, when that is one of the stage's own
            const pxr::UsdPrim source = spec->GetLayer() == stage_->GetRootLayer() ? stage_->GetPrimAtPath(spec->GetPath()) : pxr::UsdPrim();
            const bool read = source && source.IsA<pxr::UsdShadeMaterial>() && source.IsActive() && source.IsDefined() && !source.IsAbstract();
            return read && !source.IsInPrototype() ? source.GetPath() : own.GetPath();
        }
    }
    return own.GetPath();
}

void Materials::read(const boost::filesystem::path& libraries) {
    const pxr::UsdPrimRange range = pxr::UsdPrimRange::Stage(stage_, pxr::UsdTraverseInstanceProxies());
    for (auto prim = range.begin(); prim != range.end(); ++prim) {
        if (prim->IsA<pxr::UsdShadeMaterial>()) {
            prim.PruneChildren();
            if (indices_.emplace(pathOf(*prim), materials_.size()).second) {
                add(pxr::UsdShadeMaterial(*prim));
            }
        }
    }
    v3d::material::materialx::Read translated = v3d::material::materialx::onOpenPbr(materials_, libraries);
    materials_ = std::move(translated.materials);
    notes_.insert(notes_.end(), translated.notes.begin(), translated.notes.end());
}

std::optional<std::size_t> Materials::boundTo(const pxr::UsdPrim& prim) {
    const pxr::UsdShadeMaterial material =
        pxr::UsdShadeMaterialBindingAPI(prim).ComputeBoundMaterial(&bindings_, &collections_, pxr::UsdShadeTokens->full);
    if (!material) {
        return std::nullopt;
    }
    const auto found = indices_.find(pathOf(material.GetPrim()));
    return found != indices_.end() ? std::optional<std::size_t>(found->second) : std::nullopt;
}

void Materials::addSlots(const pxr::UsdPrim& content, Mesh* mesh) {
    std::map<std::size_t, std::int32_t> slots;
    const auto slotOf = [this, mesh, &slots](std::size_t material) {
        const auto [found, made] = slots.try_emplace(material, Mesh::NO_SLOT);
        if (made) {
            found->second = static_cast<std::int32_t>(mesh::addSlot(&mesh->slots, materials_[material].name, material));
        }
        return found->second;
    };
    mesh->faceSlots.assign(mesh->counts.size(), Mesh::NO_SLOT);
    const std::optional<std::size_t> own = boundTo(content);
    bool outside = false;
    for (const pxr::UsdGeomSubset& subset : pxr::UsdShadeMaterialBindingAPI(content).GetMaterialBindSubsets()) {
        // a subset with no material of its own takes the mesh's
        const std::optional<std::size_t> material = boundTo(subset.GetPrim());
        if (!material || material == own) {
            continue;
        }
        const std::int32_t slot = slotOf(*material);
        pxr::VtArray<int> faces;
        subset.GetIndicesAttr().Get(&faces, rest_);
        for (const int face : faces) {
            if (face < 0 || static_cast<std::size_t>(face) >= mesh->faceSlots.size()) {
                outside = true;
            } else if (std::int32_t& held = mesh->faceSlots[static_cast<std::size_t>(face)]; held == Mesh::NO_SLOT) {
                held = slot;
            }
        }
    }
    if (own && (slots.empty() || std::ranges::contains(mesh->faceSlots, Mesh::NO_SLOT))) {
        std::ranges::replace(mesh->faceSlots, Mesh::NO_SLOT, slotOf(*own));
    }
    if (mesh->slots.empty()) {
        mesh->faceSlots.clear();
    }
    if (outside) {
        notes_.push_back("mesh " + content.GetName().GetString() + " has a material on a face it does not have, which is left out");
    }
}

void Materials::add(const pxr::UsdShadeMaterial& source) {
    building_ = Material::make(source.GetPrim().GetName().GetString());
    building_.surface.reset();
    nodes_.clear();
    keyed_ = false;
    addSurface(source);
    addDisplacement(source);
    addVolume(source);
    if (keyed_) {
        note(" is keyed, and is read at rest");
    }
    materials_.push_back(std::move(building_));
}

void Materials::addSurface(const pxr::UsdShadeMaterial& source) {
    bool others = false;
    for (const pxr::UsdShadeOutput& output : source.GetSurfaceOutputs()) {
        // an output for a renderer is named by the renderer, a colon and the terminal
        const std::string name = output.GetBaseName().GetString();
        const std::string context = name.substr(0, name.find(':'));
        if (context != name && context != MATERIALX && output.HasConnectedSource()) {
            note("'s surface for " + context + " is left out");
            others = true;
        }
    }
    const pxr::UsdShadeShader surface = source.ComputeSurfaceSource(contexts());
    if (!surface) {
        if (!others) {
            note(" has no surface that is read");
        }
        return;
    }
    const std::string definition = definitionOf(surface);
    if (definition.empty()) {
        note("'s surface is neither MaterialX's nor UsdPreviewSurface, and is left out");
        return;
    }
    building_.surface = shaderOf(surface, definition);
}

void Materials::addDisplacement(const pxr::UsdShadeMaterial& source) {
    const pxr::UsdShadeShader node = source.ComputeDisplacementSource(contexts());
    if (!node) {
        return;
    }
    const std::string definition = definitionOf(node);
    if (definition != PREVIEW_DEFINITION) {
        if (definition.empty()) {
            note("'s displacement is neither MaterialX's nor UsdPreviewSurface, and is left out");
        } else {
            building_.displacement = shaderOf(node, definition);
        }
        return;
    }
    // UsdPreviewSurface displaces by an input of the surface, and none displaces nothing
    const pxr::UsdShadeInput input = node.GetInput(pxr::TfToken("displacement"));
    std::optional<Input> height = input ? inputOf(input) : std::nullopt;
    const Constant* constant = height ? std::get_if<Constant>(&*height) : nullptr;
    if (height && (constant == nullptr || constant->value != v3d::material::Value(0.0F))) {
        building_.displacement = Shader { .definition = DISPLACEMENT_DEFINITION, .version = {}, .inputs = { { "displacement", std::move(*height) } } };
    }
}

void Materials::addVolume(const pxr::UsdShadeMaterial& source) {
    const pxr::UsdShadeShader node = source.ComputeVolumeSource(contexts());
    if (!node) {
        return;
    }
    const std::string definition = definitionOf(node);
    if (definition.empty() || definition == PREVIEW_DEFINITION) {
        note("'s volume is not MaterialX's, and is left out");
        return;
    }
    building_.volume = shaderOf(node, definition);
}

Shader Materials::shaderOf(const pxr::UsdShadeShader& node, const std::string& definition) {
    Shader out { .definition = definition, .version = {}, .inputs = {} };
    for (const pxr::UsdShadeInput& input : node.GetInputs()) {
        const std::string name = input.GetBaseName().GetString();
        // the displacement of UsdPreviewSurface is read as the material's own terminal
        if (definition == PREVIEW_DEFINITION && name == "displacement") {
            continue;
        }
        // an input a renderer reads for itself is none of the definition's
        if (name.starts_with(MOYA)) {
            note("'s input " + name + " is moya's own, and is left out");
            continue;
        }
        std::optional<Input> given = inputOf(input);
        // Blender writes an input that UsdPreviewSurface does not have, at this value on every
        // surface whose specular is plain
        const Constant* constant = given ? std::get_if<Constant>(&*given) : nullptr;
        const bool plain = definition == PREVIEW_DEFINITION && name == "specular" && constant != nullptr && constant->value == v3d::material::Value(0.5F);
        if (given && !plain) {
            out.inputs.emplace(name, std::move(*given));
        }
    }
    return out;
}

pxr::UsdAttribute Materials::producerOf(const pxr::UsdShadeInput& input) {
    if (!input) {
        return {};
    }
    const pxr::UsdShadeAttributeVector producers = input.GetValueProducingAttributes();
    if (producers.empty()) {
        return {};
    }
    if (producers.size() > 1) {
        note("'s input " + input.GetBaseName().GetString() + " is fed by several outputs, and is read from the first");
    }
    keyed_ = keyed_ || producers.front().ValueMightBeTimeVarying();
    return producers.front();
}

std::optional<Input> Materials::inputOf(const pxr::UsdShadeInput& input) {
    const pxr::UsdAttribute producer = producerOf(input);
    if (!producer) {
        return std::nullopt;
    }
    if (pxr::UsdShadeUtils::GetType(producer.GetName()) == pxr::UsdShadeAttributeType::Output) {
        return upstreamOf(producer, input);
    }
    return constantOf(producer, input.GetBaseName().GetString());
}

std::optional<Input> Materials::constantOf(const pxr::UsdAttribute& attribute, const std::string& name) {
    pxr::VtValue value;
    if (!attribute.Get(&value, rest_)) {
        return std::nullopt;
    }
    const std::optional<Type> type = typeOf(attribute.GetTypeName());
    if (!type) {
        note("'s input " + name + " is a " + attribute.GetTypeName().GetAsToken().GetString() + ", which is left out");
        return std::nullopt;
    }
    Constant out { .type = *type, .value = 0.0F, .colourSpace = {} };
    if (value.IsHolding<float>()) {
        out.value = value.UncheckedGet<float>();
    } else if (value.IsHolding<int>()) {
        out.value = value.UncheckedGet<int>();
    } else if (value.IsHolding<bool>()) {
        out.value = value.UncheckedGet<bool>();
    } else if (value.IsHolding<pxr::GfVec2f>()) {
        const auto& pair = value.UncheckedGet<pxr::GfVec2f>();
        out.value = glm::vec2(pair[0], pair[1]);
    } else if (value.IsHolding<pxr::GfVec3f>()) {
        const auto& triple = value.UncheckedGet<pxr::GfVec3f>();
        out.value = glm::vec3(triple[0], triple[1], triple[2]);
    } else if (value.IsHolding<pxr::GfVec4f>()) {
        const auto& quad = value.UncheckedGet<pxr::GfVec4f>();
        out.value = glm::vec4(quad[0], quad[1], quad[2], quad[3]);
    } else if (value.IsHolding<std::string>()) {
        out.value = value.UncheckedGet<std::string>();
    } else if (value.IsHolding<pxr::TfToken>()) {
        const std::string& text = value.UncheckedGet<pxr::TfToken>().GetString();
        if (name == "opacityMode") {
            // MaterialX's definition of UsdPreviewSurface numbers the modes
            return Constant { .type = Type::Integer, .value = text == "presence" ? 1 : 0, .colourSpace = {} };
        }
        out.value = text;
    } else if (value.IsHolding<pxr::SdfAssetPath>()) {
        const std::string file = fileOf(attribute);
        if (file.empty()) {
            return std::nullopt;
        }
        out.value = file;
        out.colourSpace = attribute.GetColorSpace().GetString();
        return out;
    }
    if (v3d::material::isColour(*type)) {
        const std::string space = pxr::UsdColorSpaceAPI::ComputeColorSpaceName(attribute).GetString();
        out.colourSpace = space.empty() ? std::string(LINEAR) : space;
    }
    return out;
}

std::optional<Input> Materials::upstreamOf(const pxr::UsdAttribute& output, const pxr::UsdShadeInput& input) {
    const pxr::UsdShadeShader node(output.GetPrim());
    const std::string id = identifierOf(node);
    const std::string name = pxr::UsdShadeUtils::GetBaseNameAndType(output.GetName()).first.GetString();
    if (id == "UsdUVTexture") {
        return textureOf(node, name, input);
    }
    if (id.starts_with("UsdPrimvarReader_")) {
        const std::string primvar = nameOf(node, "varname");
        if (!primvar.empty()) {
            return v3d::material::Attribute { .name = primvar };
        }
        note("'s node " + node.GetPrim().GetName().GetString() + " names no primvar, and is left out");
        return std::nullopt;
    }
    if (id.starts_with(DEFINITION)) {
        return v3d::material::Output { .node = nodeOf(node, id), .output = name == "out" ? std::string() : name };
    }
    note("'s input " + input.GetBaseName().GetString() + " is fed by " + output.GetPrim().GetName().GetString() + (id.empty() ? "" : ", a " + id) +
        ", which is left out");
    return std::nullopt;
}

std::string Materials::nodeOf(const pxr::UsdShadeShader& node, const std::string& definition) {
    const auto found = nodes_.find(node.GetPath());
    if (found != nodes_.end()) {
        return found->second;
    }
    // two node graphs can each hold a node of one name
    const std::string base = node.GetPrim().GetName().GetString();
    std::string name = base;
    for (int count = 1; building_.nodes.contains(name); count++) {
        name = base + "_" + std::to_string(count);
    }
    // the node has its name before its inputs are read, so one that reads itself ends there
    nodes_.emplace(node.GetPath(), name);
    building_.nodes.emplace(name, v3d::material::Node { .definition = definition, .inputs = {} });
    Shader read = shaderOf(node, definition);
    building_.nodes.at(name).inputs = std::move(read.inputs);
    return name;
}

std::optional<Input> Materials::textureOf(const pxr::UsdShadeShader& node, const std::string& output, const pxr::UsdShadeInput& input) {
    const std::string to = input.GetBaseName().GetString();
    const std::optional<Type> type = typeOf(input.GetTypeName());
    const std::size_t channel = std::string_view("rgba").find(output);
    const bool one = output.size() == 1 && channel != std::string_view::npos;
    if (!type || one != (*type == Type::Float) || (!one && (output != "rgb" || v3d::material::widthOf(*type) != 3))) {
        note("'s input " + to + " is not of the type of its texture's " + output + ", and is left out");
        return std::nullopt;
    }
    const pxr::UsdAttribute file = producerOf(node.GetInput(pxr::TfToken("file")));
    Texture out;
    out.file = file ? fileOf(file) : std::string();
    if (out.file.empty()) {
        note("'s input " + to + " has a texture that names no file, and is left out");
        return std::nullopt;
    }
    const bool normal = v3d::material::isNormal(to);
    const std::string space = nameOf(node, "sourceColorSpace");
    if (space == "sRGB") {
        out.colourSpace = "srgb_rec709_scene";
    } else if (space == "raw") {
        out.colourSpace = "data";
    } else {
        out.colourSpace = file.GetColorSpace().GetString();
    }
    out.wrapU = wrapOf(node, "wrapS");
    out.wrapV = wrapOf(node, "wrapT");
    if (one) {
        out.channel = static_cast<Texture::Channel>(channel + 1);
    }
    if (!adjust(node, normal, &out)) {
        note("'s input " + to + " has a texture whose scale and bias are not a normal map's, and is left out");
        return std::nullopt;
    }
    if (one) {
        out.scale = glm::vec4(out.scale[static_cast<glm::length_t>(channel)], 1.0F, 1.0F, 1.0F);
        out.bias = glm::vec4(out.bias[static_cast<glm::length_t>(channel)], 0.0F, 0.0F, 0.0F);
    } else {
        // only the three components that are read keep a scale and a bias
        out.scale.w = 1.0F;
        out.bias.w = 0.0F;
    }
    placeOf(node.GetInput(pxr::TfToken("st")), &out);
    return out;
}

bool Materials::adjust(const pxr::UsdShadeShader& node, bool normal, Texture* texture) {
    // how far apart numbers a file rounds can be
    constexpr float NEAR = 1e-4F;
    const pxr::GfVec4f scale = valueOf(node, "scale", pxr::GfVec4f(1.0F));
    const pxr::GfVec4f bias = valueOf(node, "bias", pxr::GfVec4f(0.0F));
    if (!normal) {
        texture->scale = glm::vec4(scale[0], scale[1], scale[2], scale[3]);
        texture->bias = glm::vec4(bias[0], bias[1], bias[2], bias[3]);
        return true;
    }
    // a map's sample t stands for the normal 2t - 1, with x and y scaled by its strength, and y
    // turned over where green points down
    const auto near = [](float one, float other) { return std::abs(one - other) <= NEAR; };
    const float strength = scale[0] / 2.0F;
    const bool held = strength >= 0.0F && near(std::abs(scale[1]), scale[0]) && near(scale[2], 2.0F) && near(bias[0], -strength) &&
        near(bias[1], -scale[1] / 2.0F) && near(bias[2], -1.0F);
    texture->normalScale = strength;
    texture->green = scale[1] < 0.0F ? Texture::Green::Down : Texture::Green::Up;
    return held;
}

void Materials::placeOf(const pxr::UsdShadeInput& uvs, Texture* texture) {
    pxr::UsdAttribute producer = producerOf(uvs);
    if (!producer || pxr::UsdShadeUtils::GetType(producer.GetName()) != pxr::UsdShadeAttributeType::Output) {
        return;
    }
    pxr::UsdShadeShader node(producer.GetPrim());
    if (identifierOf(node) == "UsdTransform2d") {
        const pxr::GfVec2f scale = valueOf(node, "scale", pxr::GfVec2f(1.0F));
        const pxr::GfVec2f moved = valueOf(node, "translation", pxr::GfVec2f(0.0F));
        texture->uvScale = glm::vec2(scale[0], scale[1]);
        texture->rotation = glm::radians(valueOf(node, "rotation", 0.0F));
        texture->offset = glm::vec2(moved[0], moved[1]);
        producer = producerOf(node.GetInput(pxr::TfToken("in")));
        if (!producer || pxr::UsdShadeUtils::GetType(producer.GetName()) != pxr::UsdShadeAttributeType::Output) {
            return;
        }
        node = pxr::UsdShadeShader(producer.GetPrim());
    }
    if (!identifierOf(node).starts_with("UsdPrimvarReader_")) {
        note("'s node " + node.GetPrim().GetName().GetString() + " gives a texture its UVs and is not read, so the mesh's first are used");
        return;
    }
    const std::string set = nameOf(node, "varname");
    texture->uvs = set == FIRST_UV ? std::string() : set;
}

Texture::Wrap Materials::wrapOf(const pxr::UsdShadeShader& node, const char* input) {
    const std::string mode = nameOf(node, input);
    if (mode == "clamp" || mode == "black") {
        if (mode == "black") {
            note(" has a texture that is black outside its image, which is read as clamped to its edge");
        }
        return Texture::Wrap::Clamp;
    }
    return mode == "mirror" ? Texture::Wrap::Mirror : Texture::Wrap::Repeat;
}

template <typename T>
T Materials::valueOf(const pxr::UsdShadeShader& node, const char* input, const T& fallback) {
    const pxr::UsdAttribute producer = producerOf(node.GetInput(pxr::TfToken(input)));
    T value = fallback;
    return producer && producer.Get(&value, rest_) ? value : fallback;
}

std::string Materials::nameOf(const pxr::UsdShadeShader& node, const char* input) {
    const pxr::UsdAttribute producer = producerOf(node.GetInput(pxr::TfToken(input)));
    pxr::VtValue value;
    if (!producer || !producer.Get(&value, rest_)) {
        return {};
    }
    if (value.IsHolding<pxr::TfToken>()) {
        return value.UncheckedGet<pxr::TfToken>().GetString();
    }
    return value.IsHolding<std::string>() ? value.UncheckedGet<std::string>() : std::string();
}

std::string Materials::fileOf(const pxr::UsdAttribute& attribute) {
    pxr::SdfAssetPath asset;
    if (!attribute.Get(&asset, rest_) || asset.GetAssetPath().empty()) {
        return {};
    }
    std::string path = asset.GetResolvedPath();
    if (path.empty()) {
        // a set of tiles is no one file, and a file that is not there is still named
        const pxr::SdfPropertySpecHandleVector specs = attribute.GetPropertyStack(rest_);
        const pxr::SdfLayerHandle layer = specs.empty() ? pxr::SdfLayerHandle(stage_->GetRootLayer()) : specs.front()->GetLayer();
        path = pxr::UsdShadeUdimUtils::ResolveUdimPath(asset.GetAssetPath(), layer);
        if (path.empty()) {
            path = pxr::SdfComputeAssetPathRelativeToLayer(layer, asset.GetAssetPath());
        }
    }
    if (!pxr::ArIsPackageRelativePath(path)) {
        return boost::filesystem::path(path).lexically_normal().generic_string();
    }
    if (const auto found = embedded_.find(path); found != embedded_.end()) {
        return found->second;
    }
    const std::shared_ptr<pxr::ArAsset> opened = pxr::ArGetResolver().OpenAsset(pxr::ArResolvedPath(path));
    const std::shared_ptr<const char> bytes = opened ? opened->GetBuffer() : nullptr;
    if (!bytes) {
        note("'s image " + asset.GetAssetPath() + " cannot be read from its package");
        return {};
    }
    const boost::filesystem::path inner(pxr::ArSplitPackageRelativePathInner(path).second);
    std::string name = addImage(&images_, inner.filename().string(), std::string(bytes.get(), opened->GetSize()));
    embedded_.emplace(path, name);
    return name;
}

std::optional<Type> Materials::typeOf(const pxr::SdfValueTypeName& name) {
    if (name == pxr::SdfValueTypeNames->Color3f) {
        return Type::Color3;
    }
    if (name == pxr::SdfValueTypeNames->Color4f) {
        return Type::Color4;
    }
    // a value of any other role holds the same numbers
    const pxr::TfType held = name.GetType();
    const std::pair<pxr::SdfValueTypeName, Type> types[] = { { pxr::SdfValueTypeNames->Float, Type::Float }, { pxr::SdfValueTypeNames->Int, Type::Integer },
        { pxr::SdfValueTypeNames->Bool, Type::Boolean }, { pxr::SdfValueTypeNames->Float2, Type::Vector2 },
        { pxr::SdfValueTypeNames->Float3, Type::Vector3 }, { pxr::SdfValueTypeNames->Float4, Type::Vector4 },
        { pxr::SdfValueTypeNames->String, Type::String }, { pxr::SdfValueTypeNames->Token, Type::String },
        { pxr::SdfValueTypeNames->Asset, Type::Filename } };
    for (const auto& [each, type] : types) {
        if (held == each.GetType()) {
            return type;
        }
    }
    return std::nullopt;
}

};  // namespace v3d::interchange::usd::internal
