/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reader.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/materialx/Translate.h>
#include <api/material/Node.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Element.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Folder.h"
#include "Values.h"

namespace v3d::material::materialx::internal {

namespace {

namespace mx = MaterialX;

};  // namespace

Reader::Reader(mx::DocumentPtr document) : document_(std::move(document)) {
}

Read Reader::read() {
    std::map<std::string, mx::NodePtr> volumes;
    for (const mx::NodePtr& node : document_->getMaterialNodes()) {
        if (node->getCategory() == "volumematerial") {
            volumes.emplace(node->getName(), node);
        }
    }
    std::set<std::string> joined;
    for (const mx::NodePtr& node : document_->getMaterialNodes()) {
        if (node->getCategory() != "surfacematerial") {
            continue;
        }
        begin(node->getName());
        building_.surface = shader(node, "surface");
        building_.displacement = shader(node, "displacement");
        if (node->getInput("backsurfaceshader")) {
            out_.notes.push_back("material " + node->getName() + "'s back surface is left out");
        }
        const auto volume = volumes.find(node->getName() + "_volume");
        if (volume != volumes.end()) {
            building_.volume = shader(volume->second, "volume");
            joined.insert(volume->first);
        }
        out_.materials.push_back(std::move(building_));
    }
    for (const auto& [name, node] : volumes) {
        if (joined.contains(name)) {
            continue;
        }
        begin(name);
        building_.volume = shader(node, "volume");
        out_.materials.push_back(std::move(building_));
    }
    return std::move(out_);
}

void Reader::begin(const std::string& name) {
    material_ = name;
    names_.clear();
    nodes_.clear();
    building_ = Material {};
    building_.name = name;
    building_.id = Id::make();
}

std::optional<Shader> Reader::shader(const mx::NodePtr& material, const std::string& terminal) {
    const mx::InputPtr in = material->getInput(terminal + "shader");
    mx::NodePtr node = in ? in->getConnectedNode() : nullptr;
    if (!node) {
        return std::nullopt;
    }
    mx::NodeDefPtr def = node->getNodeDef();
    if (!def) {
        out_.notes.push_back("material " + material_ + "'s " + terminal + " " + node->getName() + " has no definition in the libraries, and is left out");
        return std::nullopt;
    }
    if (terminal == "surface" && !translatorOf(def->getName()).empty()) {
        const std::string from = def->getName();
        const std::vector<std::string> left = untranslated(node);
        node = translated(document_, node, out_.notes);
        def = node->getNodeDef();
        if (!def) {
            return std::nullopt;
        }
        if (def->getName() != from) {
            out_.translated.push_back("material " + material_ + "'s surface of " + from + " is translated onto OpenPBR Surface");
            for (const std::string& input : left) {
                out_.notes.push_back("material " + material_ + "'s " + input + " has no counterpart in OpenPBR Surface, and is left out");
            }
            Shader out { .definition = def->getName(), .version = def->getVersionString(), .inputs = translatedInputs(node, def) };
            dropUnseen(&out.inputs);
            building_.surface = out;
            dropUnread();
            return out;
        }
    } else if (terminal == "surface" && def->getName() != kOpenPbrSurface) {
        out_.notes.push_back("material " + material_ + "'s surface is " + def->getName() + ", not OpenPBR Surface");
    }
    Shader out;
    out.definition = def->getName();
    out.version = node->hasVersionString() ? node->getVersionString() : def->getVersionString();
    out.inputs = inputsOf(node, def);
    out.position = positionOf(node);
    return out;
}

std::optional<glm::vec2> Reader::positionOf(const mx::NodePtr& node) {
    glm::vec2 out { 0.0F };
    for (const auto& [attribute, into] : { std::pair(kAcross, &out.x), std::pair(kDown, &out.y) }) {
        const std::string& text = node->getAttribute(attribute);
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), *into);
        if (error != std::errc() || end != text.data() + text.size() || !std::isfinite(*into)) {
            return std::nullopt;
        }
    }
    return out;
}

std::map<std::string, Input> Reader::inputsOf(const mx::NodePtr& node, const mx::NodeDefPtr& def) {
    std::map<std::string, Input> out;
    for (const mx::InputPtr& input : node->getInputs()) {
        const mx::InputPtr declared = def->getActiveInput(input->getName());
        const std::optional<Type> type = typeNamed(declared ? declared->getType() : input->getType());
        if (!type) {
            out_.notes.push_back("material " + material_ + "'s input " + input->getName() + " of " + node->getName() + " is a " + input->getType() +
                ", which a material does not hold, and is left out");
            continue;
        }
        if (std::optional<Input> read = inputOf(input, *type)) {
            out.emplace(input->getName(), std::move(*read));
        }
    }
    return out;
}

std::map<std::string, Input> Reader::translatedInputs(const mx::NodePtr& node, const mx::NodeDefPtr& def) {
    std::map<std::string, Input> out;
    Kept kept;
    for (const mx::InputPtr& input : node->getInputs()) {
        const std::string& name = input->getName();
        const mx::InputPtr declared = def->getActiveInput(name);
        const std::optional<Type> type = typeNamed(declared ? declared->getType() : input->getType());
        if (!type) {
            continue;
        }
        std::optional<Input> read = translatedInput(input, *type, &kept);
        if (read && !atDefault(name, *read)) {
            out.emplace(name, std::move(*read));
        }
    }
    if (!kept.node.empty()) {
        std::erase_if(building_.nodes.at(kept.node).inputs, [&kept](const auto& each) { return !kept.inputs.contains(each.first); });
    }
    return out;
}

std::optional<Input> Reader::translatedInput(const mx::InputPtr& input, Type type, Kept* kept) {
    const mx::NodePtr from = input->getConnectedNode();
    if (!from || !from->getCategory().ends_with("_to_open_pbr_surface")) {
        return inputOf(input, type);
    }
    const Folder folder(from);
    if (const std::optional<Folder::Term> term = folder.output(input->getOutputString())) {
        if (term->absent) {
            return std::nullopt;
        }
        if (term->given) {
            return inputOf(term->given, type);
        }
        if (term->texture) {
            return *term->texture;
        }
        if (term->constant) {
            return *term->constant;
        }
    }
    std::optional<Input> read = inputOf(input, type);
    if (const Output* output = read ? std::get_if<Output>(&*read) : nullptr) {
        kept->node = output->node;
        kept->inputs.merge(folder.needs(input->getOutputString()));
    }
    return read;
}

bool Reader::atDefault(const std::string& name, const Input& input) {
    const Parameter* parameter = openPbrInput(name);
    const Constant* constant = std::get_if<Constant>(&input);
    return constant != nullptr && parameter != nullptr && parameter->geometry.empty() && constant->value == parameter->value;
}

void Reader::dropUnseen(std::map<std::string, Input>* inputs) {
    // each lobe's weight, and what the names of the lobe's other inputs start with
    struct Lobe {
        std::string_view weight;
        std::string_view prefix;
        std::string_view normal;
    };
    constexpr std::array<Lobe, 6> LOBES { {
        { .weight = "transmission_weight", .prefix = "transmission_", .normal = {} },
        { .weight = "subsurface_weight", .prefix = "subsurface_", .normal = {} },
        { .weight = "coat_weight", .prefix = "coat_", .normal = "geometry_coat_normal" },
        { .weight = "fuzz_weight", .prefix = "fuzz_", .normal = {} },
        { .weight = "thin_film_weight", .prefix = "thin_film_", .normal = {} },
        { .weight = "emission_luminance", .prefix = "emission_", .normal = {} }
    } };
    const auto zero = [inputs](std::string_view name) {
        const auto found = inputs->find(std::string(name));
        const Constant* constant = found != inputs->end() ? std::get_if<Constant>(&found->second) : nullptr;
        return constant != nullptr && componentsOf(constant->value) == glm::vec4(0.0F);
    };
    for (const Lobe& lobe : LOBES) {
        // an input at its default was left out, and each of these weights is zero by default
        const bool unseen = !inputs->contains(std::string(lobe.weight)) || (lobe.weight == "emission_luminance" && zero("emission_color"));
        if (unseen) {
            std::erase_if(*inputs, [&lobe](const auto& each) { return each.first.starts_with(lobe.prefix) || each.first == lobe.normal; });
        }
    }
}

void Reader::dropUnread() {
    std::set<std::string> read;
    std::vector<std::string> pending;
    const auto follow = [&pending](const std::map<std::string, Input>& inputs) {
        for (const auto& [name, input] : inputs) {
            if (const Output* output = std::get_if<Output>(&input)) {
                pending.push_back(output->node);
            }
        }
    };
    for (const std::optional<Shader>* shader : { &building_.surface, &building_.displacement, &building_.volume }) {
        if (*shader) {
            follow((*shader)->inputs);
        }
    }
    while (!pending.empty()) {
        const std::string name = pending.back();
        pending.pop_back();
        if (const auto node = building_.nodes.find(name); node != building_.nodes.end() && read.insert(name).second) {
            follow(node->second.inputs);
        }
    }
    std::erase_if(building_.nodes, [&read](const auto& each) { return !read.contains(each.first); });
    std::erase_if(nodes_, [&read](const auto& each) { return !read.contains(each.second); });
}

std::optional<Input> Reader::inputOf(const mx::InputPtr& input, Type type) {
    const std::optional<Source> source = sourceOf(input);
    if (!source) {
        return std::nullopt;
    }
    if (source->value) {
        const std::optional<Value> value = valueOf(*source->value, type);
        if (!value) {
            out_.notes.push_back("material " + material_ + "'s input " + input->getName() + " holds no " + std::string(nameOf(type)) + ", and is left out");
            return std::nullopt;
        }
        return Constant { .type = type, .value = *value, .colourSpace = interopSpace(source->value->getColorSpace()) };
    }
    const Upstream& upstream = source->upstream;
    if (upstream.output.empty()) {
        if (isNormal(input->getName()) && type == Type::Vector3) {
            if (std::optional<Texture> map = normalMap(upstream.node)) {
                return *map;
            }
        } else if (std::optional<Texture> read = textureOf(upstream.node, type)) {
            return *read;
        }
        if (shaped(upstream.node, "geompropvalue", { "geomprop" })) {
            if (const std::optional<Value> name = valueAt(upstream.node, "geomprop", Type::String)) {
                return Attribute { .name = std::get<std::string>(*name) };
            }
        }
    }
    const std::optional<std::string> name = pattern(upstream.node);
    if (!name) {
        return std::nullopt;
    }
    return Output { .node = *name, .output = upstream.output };
}

std::optional<std::string> Reader::pattern(const mx::NodePtr& node) {
    const auto known = nodes_.find(node.get());
    if (known != nodes_.end()) {
        return known->second;
    }
    const mx::NodeDefPtr def = node->getNodeDef();
    if (!def) {
        out_.notes.push_back("material " + material_ + "'s node " + node->getName() + " has no definition in the libraries, and is left out");
        return std::nullopt;
    }
    std::string name = node->getName();
    const mx::ElementPtr parent = node->getParent();
    if (names_.contains(name) && parent && !parent->isA<mx::Document>()) {
        name = parent->getName() + "_" + name;
    }
    for (int suffix = 2; names_.contains(name); ++suffix) {
        name = node->getName() + std::to_string(suffix);
    }
    names_.insert(name);
    nodes_.emplace(node.get(), name);
    building_.nodes[name] = Node { .definition = def->getName(), .inputs = {}, .position = positionOf(node) };
    std::map<std::string, Input> inputs = inputsOf(node, def);
    building_.nodes[name].inputs = std::move(inputs);
    return name;
}

std::optional<Reader::Source> Reader::sourceOf(const mx::InputPtr& input) {
    mx::InputPtr at = input;
    // an interface's input is given its value or its connection by the graph's own input, which
    // may be an interface's input in turn
    for (int depth = 0; at && at->hasInterfaceName(); ++depth) {
        if (depth > 64) {
            return std::nullopt;
        }
        at = at->getInterfaceInput();
    }
    if (!at) {
        return std::nullopt;
    }
    if (at->hasNodeGraphString()) {
        const mx::OutputPtr output = at->getConnectedOutput();
        if (!output) {
            return std::nullopt;
        }
        const mx::NodePtr node = output->getConnectedNode();
        return node ? std::optional<Source>(Source { .value = nullptr, .upstream = { .node = node, .output = output->getOutputString() } }) : std::nullopt;
    }
    if (at->hasNodeName()) {
        const mx::NodePtr node = at->getConnectedNode();
        return node ? std::optional<Source>(Source { .value = nullptr, .upstream = { .node = node, .output = at->getOutputString() } }) : std::nullopt;
    }
    if (at->hasValueString()) {
        return Source { .value = at, .upstream = {} };
    }
    return std::nullopt;
}

mx::NodePtr Reader::feeding(const mx::NodePtr& node, const std::string& input) {
    const mx::InputPtr in = node ? node->getInput(input) : nullptr;
    const std::optional<Source> source = in ? sourceOf(in) : std::nullopt;
    return source && source->upstream.node && source->upstream.output.empty() ? source->upstream.node : nullptr;
}

std::optional<Value> Reader::valueAt(const mx::NodePtr& node, const std::string& input, Type type) {
    const mx::InputPtr in = node->getInput(input);
    const std::optional<Source> source = in ? sourceOf(in) : std::nullopt;
    return source && source->value ? valueOf(*source->value, type) : std::nullopt;
}

bool Reader::shaped(const mx::NodePtr& node, std::string_view category, std::initializer_list<std::string_view> inputs) {
    if (!node || node->getCategory() != category) {
        return false;
    }
    return std::ranges::all_of(node->getInputs(), [&inputs](const mx::InputPtr& input) {
        return std::ranges::find(inputs, input->getName()) != inputs.end();
    });
}

std::optional<Texture::Wrap> Reader::wrapNamed(const std::string& name) {
    if (name == "periodic") {
        return Texture::Wrap::Repeat;
    }
    if (name == "clamp") {
        return Texture::Wrap::Clamp;
    }
    if (name == "mirror") {
        return Texture::Wrap::Mirror;
    }
    return std::nullopt;
}

std::optional<Texture::Filter> Reader::filterNamed(const std::string& name) {
    if (name == "linear") {
        return Texture::Filter::Linear;
    }
    if (name == "closest") {
        return Texture::Filter::Closest;
    }
    if (name == "cubic") {
        return Texture::Filter::Cubic;
    }
    return std::nullopt;
}

std::optional<std::string> Reader::textAt(const mx::NodePtr& node, const std::string& input) {
    if (node->getInput(input)) {
        const std::optional<Value> value = valueAt(node, input, Type::String);
        return value ? std::optional<std::string>(std::get<std::string>(*value)) : std::nullopt;
    }
    const mx::NodeDefPtr def = node->getNodeDef();
    const mx::InputPtr declared = def ? def->getActiveInput(input) : nullptr;
    if (!declared || declared->getType() != "string") {
        return std::nullopt;
    }
    return declared->getValueString();
}

bool Reader::readUvs(const mx::NodePtr& image, Texture& texture) {
    if (!image->getInput("texcoord")) {
        return true;
    }
    mx::NodePtr at = feeding(image, "texcoord");
    if (shaped(at, "add", { "in1", "in2" }) && at->getType() == "vector2") {
        const std::optional<Value> offset = valueAt(at, "in2", Type::Vector2);
        if (!offset) {
            return false;
        }
        texture.offset = std::get<glm::vec2>(*offset);
        at = feeding(at, "in1");
    }
    if (shaped(at, "rotate2d", { "in", "amount" })) {
        const std::optional<Value> amount = valueAt(at, "amount", Type::Float);
        if (!amount) {
            return false;
        }
        texture.rotation = glm::radians(std::get<float>(*amount));
        at = feeding(at, "in");
    }
    if (shaped(at, "multiply", { "in1", "in2" }) && at->getType() == "vector2") {
        const std::optional<Value> scale = valueAt(at, "in2", Type::Vector2);
        if (!scale) {
            return false;
        }
        texture.uvScale = std::get<glm::vec2>(*scale);
        at = feeding(at, "in1");
    }
    if (shaped(at, "texcoord", {}) && at->getType() == "vector2") {
        return true;
    }
    if (shaped(at, "geompropvalue", { "geomprop" }) && at->getType() == "vector2") {
        const std::optional<Value> name = valueAt(at, "geomprop", Type::String);
        if (!name) {
            return false;
        }
        texture.uvs = std::get<std::string>(*name);
        return true;
    }
    return false;
}

bool Reader::readImage(const mx::NodePtr& image, Texture& texture) {
    if (!shaped(image, "image", { "file", "texcoord", "uaddressmode", "vaddressmode", "filtertype" })) {
        return false;
    }
    const mx::InputPtr file = image->getInput("file");
    const std::optional<Value> name = file ? valueOf(*file, Type::Filename) : std::nullopt;
    if (!name || file->hasInterfaceName()) {
        return false;
    }
    texture.file = std::get<std::string>(*name);
    texture.colourSpace = interopSpace(file->getColorSpace());
    const std::optional<std::string> wrapU = textAt(image, "uaddressmode");
    const std::optional<std::string> wrapV = textAt(image, "vaddressmode");
    const std::optional<std::string> filter = textAt(image, "filtertype");
    const std::optional<Texture::Wrap> u = wrapU ? wrapNamed(*wrapU) : std::nullopt;
    const std::optional<Texture::Wrap> v = wrapV ? wrapNamed(*wrapV) : std::nullopt;
    const std::optional<Texture::Filter> filtered = filter ? filterNamed(*filter) : std::nullopt;
    if (!u || !v || !filtered) {
        return false;
    }
    texture.wrapU = *u;
    texture.wrapV = *v;
    texture.filter = *filtered;
    return readUvs(image, texture);
}

std::optional<Texture> Reader::normalMap(const mx::NodePtr& top) {
    if (!shaped(top, "normalmap", { "in", "scale" })) {
        return std::nullopt;
    }
    Texture texture;
    if (top->getInput("scale")) {
        const std::optional<Value> scale = valueAt(top, "scale", Type::Float);
        if (!scale) {
            return std::nullopt;
        }
        texture.normalScale = std::get<float>(*scale);
    }
    mx::NodePtr at = feeding(top, "in");
    if (shaped(at, "add", { "in1", "in2" }) && valueAt(at, "in2", Type::Vector3) == Value(glm::vec3(0.0F, 1.0F, 0.0F))) {
        const mx::NodePtr turned = feeding(at, "in1");
        if (shaped(turned, "multiply", { "in1", "in2" }) && valueAt(turned, "in2", Type::Vector3) == Value(glm::vec3(1.0F, -1.0F, 1.0F))) {
            texture.green = Texture::Green::Down;
            at = feeding(turned, "in1");
        }
    }
    return readImage(at, texture) ? std::optional<Texture>(texture) : std::nullopt;
}

std::optional<Texture> Reader::textureOf(const mx::NodePtr& top, Type type) {
    Texture out;
    mx::NodePtr at = top;
    const std::string typeName(nameOf(type));
    if (shaped(at, "add", { "in1", "in2" }) && at->getType() == typeName) {
        const std::optional<Value> bias = valueAt(at, "in2", type);
        if (!bias) {
            return std::nullopt;
        }
        out.bias = componentsOf(*bias);
        at = feeding(at, "in1");
    }
    if (shaped(at, "multiply", { "in1", "in2" }) && at->getType() == typeName) {
        const std::optional<Value> scale = valueAt(at, "in2", type);
        if (!scale) {
            return std::nullopt;
        }
        out.scale = componentsOf(*scale);
        // the components a narrower type does not have keep the scale of one
        for (int i = widthOf(type); i < 4; ++i) {
            out.scale[i] = 1.0F;
        }
        at = feeding(at, "in1");
    }
    if (type == Type::Float && shaped(at, "extract", { "in", "index" })) {
        const std::optional<Value> index = valueAt(at, "index", Type::Integer);
        if (!index || std::get<int>(*index) < 0 || std::get<int>(*index) > 3) {
            return std::nullopt;
        }
        out.channel = static_cast<Texture::Channel>(std::get<int>(*index) + 1);
        at = feeding(at, "in");
    }
    return readImage(at, out) ? std::optional<Texture>(out) : std::nullopt;
}

Read readDocument(const MaterialX::ConstDocumentPtr& document) {
    // a translation adds nodes and takes the surface's away, so the reader works on a copy
    const mx::DocumentPtr copy = mx::createDocument();
    copy->copyContentFrom(document);
    copy->setDataLibrary(document->getDataLibrary());
    return Reader(copy).read();
}

};  // namespace v3d::material::materialx::internal
