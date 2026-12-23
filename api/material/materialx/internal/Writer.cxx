/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Writer.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>
#include <MaterialXCore/Util.h>

#include <array>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Values.h"

namespace v3d::material::materialx::internal {

namespace {

namespace mx = MaterialX;

};  // namespace

Writer::Writer(mx::DocumentPtr document, mx::ConstDocumentPtr libraries, const Material& material)
    : document_(std::move(document)), libraries_(std::move(libraries)), material_(material), name_(mx::createValidName(material.name)) {
}

Writer::Written Writer::write() {
    // the material nodes first, so each takes the material's own name where it is free
    const bool surfaced = material_.surface || material_.displacement;
    mx::NodePtr surfaceMaterial;
    mx::NodePtr volumeMaterial;
    if (surfaced) {
        surfaceMaterial = addNode("ND_surfacematerial", document_, name_);
    }
    if (material_.volume) {
        volumeMaterial = addNode("ND_volumematerial", document_, surfaced ? name_ + "_volume" : name_);
    }
    if ((surfaced && !surfaceMaterial) || (material_.volume && !volumeMaterial)) {
        return v3d::type::fail("the libraries hold no surfacematerial or volumematerial");
    }
    if (Written nodes = writeNodes(); !nodes) {
        return nodes;
    }
    const std::array<std::pair<const std::optional<Shader>*, const char*>, 3> terminals { {
        { &material_.surface, "surface" }, { &material_.displacement, "displacement" }, { &material_.volume, "volume" } } };
    for (const auto& [shader, terminal] : terminals) {
        if (!shader->has_value()) {
            continue;
        }
        std::expected<mx::NodePtr, v3d::type::Failure> node = writeShader(**shader, terminal);
        if (!node) {
            return std::unexpected(node.error());
        }
        const mx::NodePtr& into = std::string(terminal) == "volume" ? volumeMaterial : surfaceMaterial;
        into->addInput(std::string(terminal) + "shader", (*node)->getType())->setConnectedNode(*node);
    }
    return {};
}

mx::NodePtr Writer::addNode(const std::string& definition, const mx::GraphElementPtr& graph, const std::string& name) const {
    const mx::NodeDefPtr def = libraries_->getNodeDef(definition);
    return def ? graph->addNodeInstance(def, graph->createValidChildName(name)) : nullptr;
}

void Writer::place(const mx::NodePtr& node, const std::optional<glm::vec2>& position) {
    if (position) {
        node->setAttribute(kAcross, valueString(position->x, Type::Float));
        node->setAttribute(kDown, valueString(position->y, Type::Float));
    }
}

const mx::NodeGraphPtr& Writer::graph() {
    if (!graph_) {
        graph_ = document_->addNodeGraph(document_->createValidChildName("NG_" + name_));
    }
    return graph_;
}

Writer::Written Writer::writeNodes() {
    for (const auto& [name, node] : material_.nodes) {
        const mx::NodePtr made = addNode(node.definition, graph(), mx::createValidName(name));
        if (!made) {
            return v3d::type::fail("material " + material_.name + "'s node " + name + " is of " + node.definition + ", which the libraries do not hold");
        }
        place(made, node.position);
        nodes_.emplace(name, made);
    }
    for (const auto& [name, node] : material_.nodes) {
        const mx::NodePtr& made = nodes_.at(name);
        for (const auto& [input, feeding] : node.inputs) {
            if (Written set = setInput(made, input, feeding, false); !set) {
                return set;
            }
        }
    }
    return {};
}

std::expected<mx::NodePtr, v3d::type::Failure> Writer::writeShader(const Shader& shader, const std::string& terminal) {
    const mx::NodeDefPtr def = libraries_->getNodeDef(shader.definition);
    if (!def) {
        return v3d::type::fail("material " + material_.name + "'s " + terminal + " is of " + shader.definition + ", which the libraries do not hold");
    }
    std::string prefix = "VS_";
    if (terminal == "surface") {
        prefix = "SR_";
    } else if (terminal == "displacement") {
        prefix = "DS_";
    }
    mx::NodePtr node = document_->addNodeInstance(def, document_->createValidChildName(prefix + name_));
    if (!shader.version.empty() && shader.version != def->getVersionString()) {
        node->setVersionString(shader.version);
    }
    place(node, shader.position);
    for (const auto& [input, feeding] : shader.inputs) {
        if (Written set = setInput(node, input, feeding, true); !set) {
            return std::unexpected(set.error());
        }
    }
    return node;
}

Writer::Written Writer::setInput(const mx::NodePtr& node, const std::string& name, const Input& input, bool outside) {
    const mx::NodeDefPtr def = node->getNodeDef();
    const mx::InputPtr declared = def ? def->getActiveInput(name) : nullptr;
    const std::string where = "material " + material_.name + "'s input " + name + " of " + node->getName();
    if (!declared) {
        return v3d::type::fail(where + " is not an input of its definition");
    }
    const std::string& typeName = declared->getType();
    if (const Constant* constant = std::get_if<Constant>(&input)) {
        const mx::InputPtr set = node->setInputValue(name, valueString(constant->value, constant->type), typeName);
        if (!constant->colourSpace.empty()) {
            set->setColorSpace(constant->colourSpace);
        }
        return {};
    }
    const std::expected<Feeding, v3d::type::Failure> feeding = feedingOf(node, declared, input, where);
    if (!feeding) {
        return std::unexpected(feeding.error());
    }
    const mx::InputPtr set = node->addInput(name, typeName);
    if (!outside) {
        connect(set, *feeding);
        return {};
    }
    const mx::OutputPtr through = graph()->addOutput(graph()->createValidChildName(name), typeName);
    connect(through, *feeding);
    set->setConnectedOutput(through);
    return {};
}

std::expected<Writer::Feeding, v3d::type::Failure> Writer::feedingOf(const mx::NodePtr& node, const mx::InputPtr& declared, const Input& input,
    const std::string& where) {
    if (const Output* reads = std::get_if<Output>(&input)) {
        const auto found = nodes_.find(reads->node);
        if (found == nodes_.end()) {
            return v3d::type::fail(where + " reads node " + reads->node + ", which the material does not have");
        }
        return Feeding { .node = found->second, .output = reads->output };
    }
    const std::string& typeName = declared->getType();
    const std::optional<Type> type = typeNamed(typeName);
    if (!type || (widthOf(*type) == 1 && *type != Type::Float)) {
        return v3d::type::fail(where + " is a " + typeName + ", which no texture or attribute gives");
    }
    const std::string& name = declared->getName();
    const std::string base = mx::createValidName(node->getName() + "_" + name);
    mx::NodePtr made;
    if (const Attribute* attribute = std::get_if<Attribute>(&input)) {
        made = addNode("ND_geompropvalue_" + typeName, graph(), base + "_attribute");
        if (made) {
            made->setInputValue("geomprop", attribute->name, "string");
        }
    } else {
        const Texture& texture = std::get<Texture>(input);
        const bool tangent = name == "normal" && node->getNodeDefString() == kTangentNormals;
        made = tangent ? tangentNodes(texture, base) : textureNodes(texture, *type, isNormal(name), base);
    }
    if (!made) {
        return v3d::type::fail(where + " needs a definition the libraries do not hold");
    }
    return Feeding { .node = made, .output = {} };
}

void Writer::connect(const mx::PortElementPtr& port, const Feeding& feeding) {
    port->setConnectedNode(feeding.node);
    if (!feeding.output.empty()) {
        port->setOutputString(feeding.output);
    }
}

mx::NodePtr Writer::fed(const mx::NodePtr& node, const std::string& input, const mx::NodePtr& from) {
    if (node && from) {
        node->addInputFromNodeDef(input)->setConnectedNode(from);
    }
    return node;
}

mx::NodePtr Writer::step(const std::string& definition, const std::string& name, const std::string& input, const mx::NodePtr& from) {
    return from ? fed(addNode(definition, graph(), name), input, from) : nullptr;
}

mx::NodePtr Writer::uvNodes(const Texture& texture, const std::string& base) {
    mx::NodePtr uvs;
    if (!texture.uvs.empty()) {
        uvs = addNode("ND_geompropvalue_vector2", graph(), base + "_uvs");
        if (uvs) {
            uvs->setInputValue("geomprop", texture.uvs, "string");
        }
    }
    const bool scaled = texture.uvScale != glm::vec2(1.0F);
    const bool turned = texture.rotation != 0.0F;
    const bool offset = texture.offset != glm::vec2(0.0F);
    if (!scaled && !turned && !offset) {
        return uvs;
    }
    if (!uvs) {
        uvs = addNode("ND_texcoord_vector2", graph(), base + "_texcoord");
    }
    if (scaled) {
        uvs = step("ND_multiply_vector2", base + "_uv_scale", "in1", uvs);
        if (uvs) {
            uvs->setInputValue("in2", valueString(texture.uvScale, Type::Vector2), "vector2");
        }
    }
    if (turned) {
        uvs = step("ND_rotate2d_vector2", base + "_uv_rotate", "in", uvs);
        if (uvs) {
            uvs->setInputValue("amount", valueString(glm::degrees(texture.rotation), Type::Float), "float");
        }
    }
    if (offset) {
        uvs = step("ND_add_vector2", base + "_uv_offset", "in1", uvs);
        if (uvs) {
            uvs->setInputValue("in2", valueString(texture.offset, Type::Vector2), "vector2");
        }
    }
    return uvs;
}

mx::NodePtr Writer::textureNodes(const Texture& texture, Type type, bool normal, const std::string& base) {
    const bool channel = type == Type::Float && texture.channel != Texture::Channel::All;
    Type imageType = type;
    if (normal) {
        imageType = Type::Vector3;
    } else if (channel) {
        imageType = texture.channel == Texture::Channel::Alpha ? Type::Color4 : Type::Color3;
    }
    const std::string imageName(nameOf(imageType));
    mx::NodePtr top = imageNode(texture, imageType, base);
    if (!top) {
        return nullptr;
    }
    if (normal) {
        return normalNodes(texture, std::move(top), base);
    }
    if (channel) {
        top = step("ND_extract_" + imageName, base + "_channel", "in", top);
        if (!top) {
            return nullptr;
        }
        top->setInputValue("index", static_cast<int>(texture.channel) - 1);
    }
    return adjustedNodes(texture, type, std::move(top), base);
}

mx::NodePtr Writer::imageNode(const Texture& texture, Type type, const std::string& base) {
    mx::NodePtr image = addNode("ND_image_" + std::string(nameOf(type)), graph(), base + "_image");
    if (!image) {
        return nullptr;
    }
    const mx::InputPtr file = image->setInputValue("file", texture.file, "filename");
    if (!texture.colourSpace.empty()) {
        file->setColorSpace(texture.colourSpace);
    }
    if (texture.wrapU != Texture::Wrap::Repeat) {
        image->setInputValue("uaddressmode", std::string(wrapName(texture.wrapU)), "string");
    }
    if (texture.wrapV != Texture::Wrap::Repeat) {
        image->setInputValue("vaddressmode", std::string(wrapName(texture.wrapV)), "string");
    }
    if (texture.filter != Texture::Filter::Linear) {
        image->setInputValue("filtertype", std::string(filterName(texture.filter)), "string");
    }
    const bool placed = !texture.uvs.empty() || texture.uvScale != glm::vec2(1.0F) || texture.rotation != 0.0F || texture.offset != glm::vec2(0.0F);
    const mx::NodePtr uvs = uvNodes(texture, base);
    if (placed && !uvs) {
        return nullptr;
    }
    if (uvs) {
        fed(image, "texcoord", uvs);
    }
    return image;
}

mx::NodePtr Writer::normalNodes(const Texture& texture, mx::NodePtr top, const std::string& base) {
    if (texture.green == Texture::Green::Down) {
        top = step("ND_multiply_vector3", base + "_green_turn", "in1", top);
        top = step("ND_add_vector3", base + "_green_lift", "in1", top);
        if (!top) {
            return nullptr;
        }
        top->setInputValue("in2", std::string("0, 1, 0"), "vector3");
        top->getConnectedNode("in1")->setInputValue("in2", std::string("1, -1, 1"), "vector3");
    }
    top = step("ND_normalmap_float", base + "_normalmap", "in", top);
    if (top && texture.normalScale != 1.0F) {
        top->setInputValue("scale", valueString(texture.normalScale, Type::Float), "float");
    }
    return top;
}

mx::NodePtr Writer::tangentNodes(const Texture& texture, const std::string& base) {
    // a sample t stands for the normal 2t - 1, with x and y scaled by the map's strength and y
    // turned over where green points down
    const float strength = texture.normalScale;
    const float green = texture.green == Texture::Green::Down ? -strength : strength;
    Texture moved = texture;
    moved.scale = glm::vec4(2.0F * strength, 2.0F * green, 2.0F, 1.0F);
    moved.bias = glm::vec4(-strength, -green, -1.0F, 0.0F);
    const mx::NodePtr image = imageNode(texture, Type::Vector3, base);
    return image ? adjustedNodes(moved, Type::Vector3, image, base) : nullptr;
}

mx::NodePtr Writer::adjustedNodes(const Texture& texture, Type type, mx::NodePtr top, const std::string& base) {
    const std::string typeName(nameOf(type));
    if (!all(texture.scale, type, 1.0F)) {
        top = step("ND_multiply_" + typeName, base + "_scale", "in1", top);
        if (!top) {
            return nullptr;
        }
        top->setInputValue("in2", valueString(valueFrom(texture.scale, type), type), typeName);
    }
    if (!all(texture.bias, type, 0.0F)) {
        top = step("ND_add_" + typeName, base + "_bias", "in1", top);
        if (!top) {
            return nullptr;
        }
        top->setInputValue("in2", valueString(valueFrom(texture.bias, type), type), typeName);
    }
    return top;
}

const char* Writer::wrapName(Texture::Wrap wrap) {
    switch (wrap) {
        case Texture::Wrap::Clamp: return "clamp";
        case Texture::Wrap::Mirror: return "mirror";
        case Texture::Wrap::Repeat: return "periodic";
    }
    return "periodic";
}

const char* Writer::filterName(Texture::Filter filter) {
    switch (filter) {
        case Texture::Filter::Closest: return "closest";
        case Texture::Filter::Cubic: return "cubic";
        case Texture::Filter::Linear: return "linear";
    }
    return "linear";
}

bool Writer::all(const glm::vec4& components, Type type, float value) {
    for (int i = 0; i < widthOf(type); ++i) {
        if (components[i] != value) {
            return false;
        }
    }
    return true;
}

std::expected<void, v3d::type::Failure> writeMaterial(const MaterialX::DocumentPtr& document, const MaterialX::ConstDocumentPtr& libraries, const Material& material) {
    return Writer(document, libraries, material).write();
}

};  // namespace v3d::material::materialx::internal
