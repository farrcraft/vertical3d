/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Network.h"

#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>
#include <MaterialXCore/Types.h>
#include <MaterialXCore/Value.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/sdf/valueTypeName.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdShade/connectableAPI.h>
#include <pxr/usd/usdShade/input.h>
#include <pxr/usd/usdShade/material.h>
#include <pxr/usd/usdShade/nodeGraph.h>
#include <pxr/usd/usdShade/output.h>
#include <pxr/usd/usdShade/shader.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "Names.h"

namespace v3d::interchange::usd::internal {

namespace {

namespace mx = MaterialX;

/** The render context of a network of MaterialX's definitions. **/
constexpr const char* CONTEXT = "mtlx";
/** What MaterialX calls the output of a node that has one. **/
constexpr const char* ONLY = "out";

/** USD's type for one of MaterialX's. One USD has none for, such as a shader, is a token. **/
pxr::SdfValueTypeName typeOf(const std::string& type) {
    static const std::map<std::string, pxr::SdfValueTypeName> types{ { "boolean", pxr::SdfValueTypeNames->Bool },
        { "integer", pxr::SdfValueTypeNames->Int }, { "float", pxr::SdfValueTypeNames->Float }, { "color3", pxr::SdfValueTypeNames->Color3f },
        { "color4", pxr::SdfValueTypeNames->Color4f }, { "vector2", pxr::SdfValueTypeNames->Float2 }, { "vector3", pxr::SdfValueTypeNames->Float3 },
        { "vector4", pxr::SdfValueTypeNames->Float4 }, { "string", pxr::SdfValueTypeNames->String }, { "filename", pxr::SdfValueTypeNames->Asset } };
    const auto found = types.find(type);
    return found == types.end() ? pxr::SdfValueTypeNames->Token : found->second;
}

/** The value of an input as USD holds it, or an empty one for a type a material does not have. **/
pxr::VtValue valueOf(const mx::InputPtr& input) {
    if (input->getType() == "filename") {
        return pxr::VtValue(pxr::SdfAssetPath(input->getValueString()));
    }
    const mx::ValuePtr value = input->getValue();
    if (!value) {
        return {};
    }
    const auto vector4 = [](const auto& numbers) { return pxr::VtValue(pxr::GfVec4f(numbers[0], numbers[1], numbers[2], numbers[3])); };
    const auto vector3 = [](const auto& numbers) { return pxr::VtValue(pxr::GfVec3f(numbers[0], numbers[1], numbers[2])); };
    if (value->isA<bool>()) {
        return pxr::VtValue(value->asA<bool>());
    }
    if (value->isA<int>()) {
        return pxr::VtValue(value->asA<int>());
    }
    if (value->isA<float>()) {
        return pxr::VtValue(value->asA<float>());
    }
    if (value->isA<std::string>()) {
        return pxr::VtValue(value->asA<std::string>());
    }
    if (value->isA<mx::Vector2>()) {
        const mx::Vector2 pair = value->asA<mx::Vector2>();
        return pxr::VtValue(pxr::GfVec2f(pair[0], pair[1]));
    }
    if (value->isA<mx::Vector3>()) {
        return vector3(value->asA<mx::Vector3>());
    }
    if (value->isA<mx::Vector4>()) {
        return vector4(value->asA<mx::Vector4>());
    }
    if (value->isA<mx::Color3>()) {
        return vector3(value->asA<mx::Color3>());
    }
    if (value->isA<mx::Color4>()) {
        return vector4(value->asA<mx::Color4>());
    }
    return {};
}

};  // namespace

std::vector<mx::NodeGraphPtr> graphsOf(const mx::DocumentPtr& document) {
    std::vector<mx::NodeGraphPtr> graphs;
    for (const mx::ElementPtr& child : document->getChildren()) {
        if (const mx::NodeGraphPtr graph = child->asA<mx::NodeGraph>()) {
            graphs.push_back(graph);
        }
    }
    return graphs;
}

Network::Network(pxr::UsdStageRefPtr stage, const pxr::SdfPath& material) : stage_(std::move(stage)), path_(material) {
}

void Network::set(const mx::InputPtr& input, pxr::UsdShadeShader* shader) {
    const pxr::VtValue value = input->hasValueString() ? valueOf(input) : pxr::VtValue();
    if (value.IsEmpty()) {
        return;
    }
    const pxr::UsdShadeInput made = shader->CreateInput(pxr::TfToken(input->getName()), typeOf(input->getType()));
    made.Set(value);
    if (input->hasColorSpace()) {
        made.GetAttr().SetColorSpace(pxr::TfToken(input->getColorSpace()));
    }
}

void Network::define(const mx::NodePtr& node, const pxr::SdfPath& parent) {
    const pxr::SdfPath path = parent.AppendChild(pxr::TfToken(identifierOf(node->getName(), "node")));
    pxr::UsdShadeShader shader = pxr::UsdShadeShader::Define(stage_, path);
    const mx::NodeDefPtr definition = node->getNodeDef();
    shader.CreateIdAttr().Set(pxr::TfToken(definition ? definition->getName() : node->getCategory()));
    for (const mx::InputPtr& input : node->getInputs()) {
        set(input, &shader);
    }
    shaders_.emplace(node->getNamePath(), shader);
}

pxr::UsdShadeOutput Network::outputOf(const mx::NodePtr& node, const std::string& name) {
    pxr::UsdShadeShader& shader = shaders_.at(node->getNamePath());
    const mx::NodeDefPtr definition = node->getNodeDef();
    const std::vector<mx::OutputPtr> outputs = definition ? definition->getActiveOutputs() : std::vector<mx::OutputPtr>();
    for (const mx::OutputPtr& output : outputs) {
        if (name.empty() || output->getName() == name) {
            return shader.CreateOutput(pxr::TfToken(output->getName()), typeOf(output->getType()));
        }
    }
    return shader.CreateOutput(pxr::TfToken(name.empty() ? ONLY : name), typeOf(node->getType()));
}

void Network::connect(const mx::NodePtr& node) {
    pxr::UsdShadeShader& shader = shaders_.at(node->getNamePath());
    for (const mx::InputPtr& input : node->getInputs()) {
        const auto made = [&shader, &input] { return shader.CreateInput(pxr::TfToken(input->getName()), typeOf(input->getType())); };
        if (const mx::OutputPtr output = input->hasNodeGraphString() ? input->getConnectedOutput() : nullptr) {
            const pxr::SdfPath graph = path_.AppendChild(pxr::TfToken(identifierOf(output->getParent()->getName(), "graph")));
            made().ConnectToSource(pxr::UsdShadeNodeGraph(stage_->GetPrimAtPath(graph)).GetOutput(pxr::TfToken(output->getName())));
        } else if (const mx::NodePtr from = input->getConnectedNode()) {
            made().ConnectToSource(outputOf(from, input->getOutputString()));
        }
    }
}

void Network::add(const mx::DocumentPtr& document) {
    std::vector<mx::NodePtr> nodes;
    std::vector<mx::NodePtr> materials;
    for (const mx::NodePtr& node : document->getNodes()) {
        if (node->getType() == "material") {
            materials.push_back(node);
            continue;
        }
        define(node, path_);
        nodes.push_back(node);
    }
    for (const mx::NodeGraphPtr& graph : graphsOf(document)) {
        const pxr::SdfPath path = path_.AppendChild(pxr::TfToken(identifierOf(graph->getName(), "graph")));
        const pxr::UsdShadeNodeGraph made = pxr::UsdShadeNodeGraph::Define(stage_, path);
        for (const mx::NodePtr& node : graph->getNodes()) {
            define(node, path);
            nodes.push_back(node);
        }
        for (const mx::OutputPtr& output : graph->getOutputs()) {
            if (const mx::NodePtr from = output->getConnectedNode()) {
                made.CreateOutput(pxr::TfToken(output->getName()), typeOf(output->getType())).ConnectToSource(outputOf(from, output->getOutputString()));
            }
        }
    }
    for (const mx::NodePtr& node : nodes) {
        connect(node);
    }

    // a volume beside a surface is on a material node of its own in MaterialX, and on the one
    // material in USD
    const pxr::UsdShadeMaterial material(stage_->GetPrimAtPath(path_));
    const pxr::TfToken context(CONTEXT);
    for (const mx::NodePtr& node : materials) {
        for (const mx::InputPtr& input : node->getInputs()) {
            const mx::NodePtr from = input->getConnectedNode();
            if (!from) {
                continue;
            }
            const pxr::UsdShadeOutput output = outputOf(from, input->getOutputString());
            if (input->getName() == "surfaceshader") {
                material.CreateSurfaceOutput(context).ConnectToSource(output);
            } else if (input->getName() == "displacementshader") {
                material.CreateDisplacementOutput(context).ConnectToSource(output);
            } else {
                material.CreateVolumeOutput(context).ConnectToSource(output);
            }
        }
    }
}

};  // namespace v3d::interchange::usd::internal
