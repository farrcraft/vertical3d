/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Material.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/materialConnectionSchema.h>
#include <pxr/imaging/hd/materialNetworkSchema.h>
#include <pxr/imaging/hd/materialNodeParameterSchema.h>
#include <pxr/imaging/hd/materialNodeSchema.h>
#include <pxr/imaging/hd/materialSchema.h>
#include <pxr/imaging/hd/primvarSchema.h>
#include <pxr/imaging/hd/schemaTypeDefs.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/schema.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/sdf/valueTypeName.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Primvar.h"
#include "Value.h"

namespace v3d::moya::hydra::prim {

namespace {

/** Each node's identifier, by its name in the network. **/
using Identifiers = std::map<std::string, std::string>;

/** The definition of a material's displacement node when UsdPreviewSurface displaces it. **/
constexpr const char * kDisplacement = "ND_displacement_float";

/**
 * A network a host gives as a legacy material holds each parameter's value type as a
 * parameter of its own, typeName: and the parameter's name, which is no input.
 **/
constexpr std::string_view kTyped = "typeName:";

/** MaterialX's definition of a node of UsdPreviewSurface's, by the node's identifier. **/
std::optional<std::string> previewDefinitionOf(const std::string & identifier) {
    static const std::map<std::string, std::string> kDefinitions { { "UsdPreviewSurface", "ND_UsdPreviewSurface_surfaceshader" },
        { "UsdUVTexture", "ND_UsdUVTexture_23" }, { "UsdTransform2d", "ND_UsdTransform2d" }, { "UsdPrimvarReader_float", "ND_UsdPrimvarReader_float" },
        { "UsdPrimvarReader_float2", "ND_UsdPrimvarReader_vector2" }, { "UsdPrimvarReader_float3", "ND_UsdPrimvarReader_vector3" },
        { "UsdPrimvarReader_float4", "ND_UsdPrimvarReader_vector4" }, { "UsdPrimvarReader_int", "ND_UsdPrimvarReader_integer" },
        { "UsdPrimvarReader_string", "ND_UsdPrimvarReader_string" }, { "UsdPrimvarReader_normal", "ND_UsdPrimvarReader_vector3" },
        { "UsdPrimvarReader_point", "ND_UsdPrimvarReader_vector3" }, { "UsdPrimvarReader_vector", "ND_UsdPrimvarReader_vector3" } };
    const auto found = kDefinitions.find(identifier);
    return found != kDefinitions.end() ? std::optional<std::string>(found->second) : std::nullopt;
}

/** An output's name as MaterialX's definition of a node names it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's identifier, then its output
std::string outputOf(const std::string & identifier, const std::string & output) {
    const bool preview = previewDefinitionOf(identifier).has_value();
    return preview && (output == "result" || output == "surface") ? "out" : output;
}

/** The object's name of a node, by the material's path and the node's name in its network. **/
std::string objectOf(const PXR_NS::SdfPath & material, const std::string & node) {
    const PXR_NS::SdfPath path(node);
    if (path.IsEmpty()) {
        return material.GetString() + ":" + node;
    }
    if (!path.IsAbsolutePath()) {
        return material.AppendPath(path).GetString();
    }
    return path.HasPrefix(material) ? path.GetString() : material.GetString() + ":" + path.GetString();
}

/** The primvar schema's role of a parameter's value type, or no role. **/
PXR_NS::TfToken roleOf(const PXR_NS::TfToken & typeName) {
    if (typeName.IsEmpty()) {
        return {};
    }
    const PXR_NS::TfToken & role = PXR_NS::SdfSchema::GetInstance().FindType(typeName).GetRole();
    if (role == PXR_NS::SdfValueRoleNames->Color) {
        return PXR_NS::HdPrimvarSchemaTokens->color;
    }
    if (role == PXR_NS::SdfValueRoleNames->Point) {
        return PXR_NS::HdPrimvarSchemaTokens->point;
    }
    if (role == PXR_NS::SdfValueRoleNames->Normal) {
        return PXR_NS::HdPrimvarSchemaTokens->normal;
    }
    if (role == PXR_NS::SdfValueRoleNames->Vector) {
        return PXR_NS::HdPrimvarSchemaTokens->vector;
    }
    return {};
}

/** The colour space of a texture's image, by the name UsdUVTexture's sourceColorSpace gives it. **/
std::string imageSpaceOf(const std::string & space) {
    if (space == "sRGB") {
        return "srgb_texture";
    }
    if (space == "raw") {
        return "Raw";
    }
    return space == "auto" ? std::string() : space;
}

/** An input of constant interpolation, of one element when its value holds one. **/
scene::Declaration inputOf(const std::string & name, const scene::Value & value, std::uint32_t width) {
    return scene::Declaration { .name = name,
        .type = value.type(),
        .count = value.size() == width ? 1U : scene::Declaration::kAny,
        .width = width,
        .fallback = value,
        .interpolation = scene::Interpolation::Constant };
}

/**
 * A parameter's value as an input of a node, or why moya cannot hold it. Its value type is the
 * schema's, or the one given when the schema has none. A colour that names no space takes the
 * unnamed space.
 **/
std::expected<scene::Declaration, v3d::type::Failure> inputOf(const std::string & name, const PXR_NS::HdMaterialNodeParameterSchema & parameter, const PXR_NS::TfToken & given,
    const std::string & unnamed) {
    const PXR_NS::HdSampledDataSourceHandle source = parameter.GetValue();
    if (!source) {
        return v3d::type::fail("has no value");
    }
    const PXR_NS::VtValue value = source->GetValue(0.0F);
    const PXR_NS::HdTokenDataSourceHandle spaceSource = parameter.GetColorSpace();
    const std::string space = spaceSource ? spaceSource->GetTypedValue(0.0F).GetString() : std::string();
    if (value.IsHolding<PXR_NS::SdfAssetPath>()) {
        return inputOf(name, scene::Value::string(fileOf(value.UncheckedGet<PXR_NS::SdfAssetPath>()), imageSpaceOf(space)), 1);
    }
    const PXR_NS::HdTokenDataSourceHandle typeName = parameter.GetTypeName();
    std::expected<Primvar, v3d::type::Failure> read = Primvar::of(name, value, roleOf(typeName ? typeName->GetTypedValue(0.0F) : given));
    if (!read) {
        return std::unexpected(read.error());
    }
    if (read->type == scene::Type::Colour) {
        read->space = space.empty() ? unnamed : space;
    }
    const scene::Declaration declared = read->declaration();
    return inputOf(name, declared.fallback, declared.width);
}

/** Gives a node's inputs the values USD names differently from MaterialX's definition. **/
void translate(const std::string & identifier, const std::string & shader, std::vector<scene::Declaration> & inputs) {
    const auto rename = [&inputs](const std::string & input, auto change) {
        const auto found = std::ranges::find(inputs, input, &scene::Declaration::name);
        if (found != inputs.end() && found->type == scene::Type::String && found->fallback.size() == 1) {
            found->fallback = scene::Value::string(change(found->fallback.stringArray().front()), found->fallback.space());
        }
    };
    if (identifier.starts_with("UsdPrimvarReader_")) {
        rename("varname", Primvar::nameOf);
    }
    if (shader.starts_with("ND_geompropvalue")) {
        rename("geomprop", Primvar::nameOf);
    }
    if (identifier != "UsdUVTexture") {
        return;
    }
    const auto wrap = [](const std::string & mode) { return mode == "repeat" || mode == "useMetadata" ? std::string("periodic") : mode; };
    rename("wrapS", wrap);
    rename("wrapT", wrap);
    // a sourceColorSpace the scene index has not moved onto the file is the file's
    const auto source = std::ranges::find(inputs, std::string("sourceColorSpace"), &scene::Declaration::name);
    if (source == inputs.end()) {
        return;
    }
    const std::string space = source->type == scene::Type::String && source->fallback.size() == 1 ? source->fallback.stringArray().front() : std::string();
    inputs.erase(source);
    const auto file = std::ranges::find(inputs, std::string("file"), &scene::Declaration::name);
    if (file != inputs.end() && file->type == scene::Type::String && file->fallback.space().empty() && file->fallback.size() == 1) {
        file->fallback = scene::Value::string(file->fallback.stringArray().front(), imageSpaceOf(space));
    }
}

/** The value types a node's typeName: parameters give, by the name of the parameter each types. **/
std::map<std::string, PXR_NS::TfToken> typesOf(const PXR_NS::HdMaterialNodeParameterContainerSchema & parameters) {
    std::map<std::string, PXR_NS::TfToken> types;
    for (const PXR_NS::TfToken & parameter : parameters.GetNames()) {
        if (!parameter.GetString().starts_with(kTyped)) {
            continue;
        }
        if (const PXR_NS::HdSampledDataSourceHandle source = parameters.Get(parameter).GetValue()) {
            const PXR_NS::VtValue value = source->GetValue(0.0F);
            if (value.IsHolding<PXR_NS::TfToken>()) {
                types.emplace(parameter.GetString().substr(kTyped.size()), value.UncheckedGet<PXR_NS::TfToken>());
            } else if (value.IsHolding<std::string>()) {
                types.emplace(parameter.GetString().substr(kTyped.size()), PXR_NS::TfToken(value.UncheckedGet<std::string>()));
            }
        }
    }
    return types;
}

/** Reads a node of a material's network into it, with the connections that feed it. **/
void readNode(const PXR_NS::SdfPath & path, Material & material, const Identifiers & identifiers, const std::string & name, const PXR_NS::HdMaterialNodeSchema & schema,
    const std::string & unnamed) {
    const std::string object = objectOf(path, name);
    const std::string & identifier = identifiers.at(name);
    Material::Node node { .name = object, .shader = previewDefinitionOf(identifier).value_or(identifier), .inputs = {} };
    const PXR_NS::HdMaterialNodeParameterContainerSchema parameters = schema.GetParameters();
    const std::map<std::string, PXR_NS::TfToken> types = typesOf(parameters);
    for (const PXR_NS::TfToken & parameter : parameters.GetNames()) {
        if (parameter.GetString().starts_with(kTyped)) {
            continue;
        }
        const auto type = types.find(parameter.GetString());
        std::expected<scene::Declaration, v3d::type::Failure> input =
            inputOf(parameter.GetString(), parameters.Get(parameter), type != types.end() ? type->second : PXR_NS::TfToken(), unnamed);
        if (!input) {
            material.notes.push_back("has the node " + name + ", whose input " + parameter.GetString() + " " + input.error().describe() + ", so it is left out");
            continue;
        }
        node.inputs.push_back(std::move(*input));
    }
    translate(identifier, node.shader, node.inputs);
    material.nodes.push_back(std::move(node));

    const PXR_NS::HdMaterialConnectionVectorContainerSchema connections = schema.GetInputConnections();
    for (const PXR_NS::TfToken & input : connections.GetNames()) {
        const PXR_NS::HdMaterialConnectionVectorSchema feeding = connections.Get(input);
        if (feeding.GetNumElements() == 0) {
            continue;
        }
        if (feeding.GetNumElements() > 1) {
            material.notes.push_back("has the node " + name + ", whose input " + input.GetString() + " is fed by " + std::to_string(feeding.GetNumElements()) +
                " outputs, so by the first");
        }
        const PXR_NS::HdMaterialConnectionSchema connection = feeding.GetElement(0);
        const PXR_NS::HdTokenDataSourceHandle upstream = connection.GetUpstreamNodePath();
        const PXR_NS::HdTokenDataSourceHandle output = connection.GetUpstreamNodeOutputName();
        const std::string from = upstream ? upstream->GetTypedValue(0.0F).GetString() : std::string();
        const auto found = identifiers.find(from);
        if (found == identifiers.end()) {
            std::string note = "has the node ";
            note.append(name).append(", whose input ").append(input.GetString()).append(" is fed by ").append(from);
            material.notes.push_back(note.append(", which is no node of its network, so it is left out"));
            continue;
        }
        material.connections.push_back(Material::Connection { .name = object + "." + input.GetString(),
            .from = objectOf(path, from),
            .output = outputOf(found->second, output ? output->GetTypedValue(0.0F).GetString() : std::string()),
            .to = object,
            .input = input.GetString() });
    }
}

/**
 * Makes a UsdPreviewSurface's displacement a node of its own, which takes the surface's
 * displacement, and gives the terminal it.
 **/
Material::Terminal displacementOf(Material & material, const std::string & surface) {
    const std::string name = surface + ".displacement";
    Material::Node node { .name = name, .shader = kDisplacement, .inputs = {} };
    const auto previewed = std::ranges::find(material.nodes, surface, &Material::Node::name);
    const auto given = std::ranges::find(previewed->inputs, std::string("displacement"), &scene::Declaration::name);
    if (given != previewed->inputs.end()) {
        node.inputs.push_back(*given);
    }
    const auto fed = std::ranges::find_if(material.connections, [&surface](const Material::Connection & one) { return one.to == surface && one.input == "displacement"; });
    if (fed != material.connections.end()) {
        Material::Connection moved = *fed;
        moved.name = name + ".displacement";
        moved.to = name;
        material.connections.push_back(std::move(moved));
    }
    material.nodes.push_back(std::move(node));
    return Material::Terminal { .node = name, .output = "out" };
}

/** Reads a material's network's terminals into it by moya's names for them. **/
void readTerminals(const PXR_NS::SdfPath & path, Material & material, const Identifiers & identifiers, const PXR_NS::HdMaterialConnectionContainerSchema & terminals) {
    static const std::set<std::string> kTerminals { "surface", "displacement", "volume" };
    for (const PXR_NS::TfToken & terminal : terminals.GetNames()) {
        if (!kTerminals.contains(terminal.GetString())) {
            material.notes.push_back("has the terminal " + terminal.GetString() + ", which moya's material does not hold, so it is left out");
            continue;
        }
        const PXR_NS::HdMaterialConnectionSchema connection = terminals.Get(terminal);
        const PXR_NS::HdTokenDataSourceHandle upstream = connection.GetUpstreamNodePath();
        const PXR_NS::HdTokenDataSourceHandle output = connection.GetUpstreamNodeOutputName();
        const std::string node = upstream ? upstream->GetTypedValue(0.0F).GetString() : std::string();
        const auto found = identifiers.find(node);
        if (found == identifiers.end()) {
            material.notes.push_back("has the terminal " + terminal.GetString() + ", which names " + node + ", no node of its network, so it is left out");
            continue;
        }
        if (terminal.GetString() == "displacement" && found->second == "UsdPreviewSurface") {
            material.terminals.emplace(terminal.GetString(), displacementOf(material, objectOf(path, node)));
            continue;
        }
        material.terminals.emplace(terminal.GetString(),
            Material::Terminal { .node = objectOf(path, node), .output = outputOf(found->second, output ? output->GetTypedValue(0.0F).GetString() : std::string()) });
    }
}

};  // namespace

Material Material::read(const PXR_NS::SdfPath & path, const PXR_NS::HdContainerDataSourceHandle & prim, const std::string & unnamed) {
    Material material;
    const PXR_NS::HdMaterialSchema schema = PXR_NS::HdMaterialSchema::GetFromParent(prim);
    static const PXR_NS::TfToken kMaterialX("mtlx");
    const PXR_NS::HdMaterialNetworkSchema network = schema.GetMaterialNetwork(PXR_NS::TfTokenVector { kMaterialX });
    if (!network) {
        material.notes.push_back("has no network of MaterialX's render context or the universal one, so it has no terminal");
        return material;
    }
    Identifiers identifiers;
    const PXR_NS::HdMaterialNodeContainerSchema nodes = network.GetNodes();
    std::vector<PXR_NS::TfToken> named;
    for (const PXR_NS::TfToken & name : nodes.GetNames()) {
        const PXR_NS::HdTokenDataSourceHandle identifier = nodes.Get(name).GetNodeIdentifier();
        if (!identifier || identifier->GetTypedValue(0.0F).IsEmpty()) {
            material.notes.push_back("has the node " + name.GetString() + ", which names no definition, so it is left out");
            continue;
        }
        identifiers.emplace(name.GetString(), identifier->GetTypedValue(0.0F).GetString());
        named.push_back(name);
    }
    for (const PXR_NS::TfToken & name : named) {
        readNode(path, material, identifiers, name.GetString(), nodes.Get(name), unnamed);
    }
    readTerminals(path, material, identifiers, network.GetTerminals());
    return material;
}

};  // namespace v3d::moya::hydra::prim
