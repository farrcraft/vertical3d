/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Networks.h"

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <vertical3d/src/scene/look/Libraries.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "Layers.h"

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::render {

namespace {

namespace mx = MaterialX;
namespace moya = v3d::moya::scene;

/** The input of a material node that names its volume's shader. **/
constexpr const char* VOLUME = "volumeshader";

/** Take the file of each texture among some inputs from the working directory. **/
void place(std::map<std::string, v3d::material::Input>* inputs) {
    for (auto& [name, input] : *inputs) {
        if (auto* const texture = std::get_if<v3d::material::Texture>(&input); texture != nullptr && !texture->file.empty()) {
            texture->file = boost::filesystem::absolute(texture->file).generic_string();
        }
    }
}

/** A material as it is written: its attributes by their primvars, and its files placed. **/
v3d::material::Material prepared(const v3d::material::Material& material) {
    v3d::material::Material made = readingPrimvars(material);
    for (std::optional<v3d::material::Shader>* const terminal : { &made.surface, &made.displacement, &made.volume }) {
        if (terminal->has_value()) {
            place(&(*terminal)->inputs);
        }
    }
    for (auto& [name, node] : made.nodes) {
        place(&node.inputs);
    }
    return made;
}

/** The numbers of a MaterialX value, which commas part. **/
std::vector<float> numbersOf(const std::string& text) {
    std::vector<float> numbers;
    std::istringstream stream(text);
    std::string part;
    while (std::getline(stream, part, ',')) {
        numbers.push_back(std::stof(part));
    }
    return numbers;
}

/** The value set on an input, or nothing when it has none. **/
std::optional<moya::Value> valueOf(const mx::InputPtr& input) {
    if (!input->hasValueString()) {
        return std::nullopt;
    }
    const std::string& text = input->getValueString();
    const std::string& type = input->getType();
    if (type == "string") {
        return moya::Value::string(text);
    }
    if (type == "filename") {
        return moya::Value::string(text, input->getActiveColorSpace());
    }
    if (type == "boolean") {
        return moya::Value::integer(text == "true" ? 1 : 0);
    }
    if (type == "integer") {
        return moya::Value::integer(std::stoi(text));
    }
    const std::vector<float> numbers = numbersOf(text);
    if (type == "float" && !numbers.empty()) {
        return moya::Value::number(numbers.front());
    }
    if (type == "color3" && numbers.size() == 3U) {
        return moya::Value::colour(glm::vec3(numbers[0], numbers[1], numbers[2]), input->getActiveColorSpace());
    }
    return moya::Value::floats(numbers);
}

/**
 * The node that feeds an input, straight or through its material's node graph, and which of its
 * outputs does. The node is null when none feeds it.
 **/
std::pair<mx::NodePtr, std::string> upstream(const mx::InputPtr& input) {
    if (!input->hasNodeGraphString()) {
        return { input->getConnectedNode(), input->getOutputString() };
    }
    const mx::NodeGraphPtr graph = input->getDocument()->getNodeGraph(input->getNodeGraphString());
    if (!graph || graph->getOutputs().empty()) {
        return {};
    }
    const mx::OutputPtr output = input->hasOutputString() ? graph->getOutput(input->getOutputString()) : graph->getOutputs().front();
    if (!output) {
        return {};
    }
    return { output->getConnectedNode(), output->getOutputString() };
}

/**
 * Adds a node of the document and every node that feeds it to a network, each once, in the order
 * moya's reader makes them.
 *
 * @param places where each node added is, by its path in the document
 * @return where the node is
 **/
// NOLINTNEXTLINE(misc-no-recursion) - a node's inputs are read through the nodes that feed them
std::size_t add(const mx::NodePtr& node, Networks::Network* network, std::map<std::string, std::size_t>* places) {
    const auto found = places->find(node->getNamePath());
    if (found != places->end()) {
        return found->second;
    }
    const std::size_t place = network->nodes.size();
    places->emplace(node->getNamePath(), place);
    const mx::NodeDefPtr definition = node->getNodeDef();
    network->nodes.push_back({ .name = node->getName(), .definition = definition ? definition->getName() : node->getCategory(), .inputs = {} });
    for (const mx::InputPtr& input : node->getInputs()) {
        if (const auto [from, output] = upstream(input); from) {
            const std::size_t source = add(from, network, places);
            network->links.push_back({ .name = from->getName() + " to " + input->getName() + " of " + node->getName(),
                .from = source,
                .output = output,
                .to = place,
                .input = input->getName() });
            continue;
        }
        const std::optional<moya::Value> value = valueOf(input);
        if (!value) {
            continue;
        }
        // a vector is one element as wide as its floats, and any other value is one of width 1
        const std::uint32_t width = value->type() == moya::Type::Float ? static_cast<std::uint32_t>(value->size()) : 1U;
        network->nodes[place].inputs.push_back(moya::Declaration{ .name = input->getName(), .type = value->type(), .width = width, .fallback = *value });
    }
    return place;
}

/** Whether a material has a terminal that makes a node of its own for its surface. **/
bool surfaced(const v3d::material::Material& material) {
    return material.surface.has_value() || material.displacement.has_value();
}

};  // namespace

Networks Networks::of(const scene::Materials& materials) {
    Networks made;
    if (materials.empty()) {
        return made;
    }
    const std::expected<mx::DocumentPtr, v3d::type::Failure>& definitions = scene::look::libraries();
    if (!definitions) {
        made.faults_.push_back("the materials are left out, because " + definitions.error().describe());
        return made;
    }
    for (const boost::shared_ptr<const v3d::material::Material>& each : materials) {
        if (!each->surface && !each->volume) {
            made.faults_.push_back("material " + each->name + " is left out, because it has neither a surface nor a volume");
            continue;
        }
        // each is written alone first, so that one that cannot be written leaves out no other
        const v3d::material::Material material = prepared(*each);
        if (const std::expected<mx::DocumentPtr, v3d::type::Failure> alone = v3d::material::materialx::write({ material }, *definitions); !alone) {
            made.faults_.push_back("material " + each->name + " is left out, because " + alone.error().describe());
            continue;
        }
        made.written_.push_back(material);
    }
    const std::expected<mx::DocumentPtr, v3d::type::Failure> document = v3d::material::materialx::write(made.written_, *definitions);
    if (!document) {
        made.faults_.push_back("the materials are left out, because " + document.error().describe());
        made.written_.clear();
        return made;
    }

    // a material with a volume and a surface has a node for each, the surface's first
    const std::vector<mx::NodePtr> nodes = (*document)->getMaterialNodes();
    std::size_t next = 0;
    for (const v3d::material::Material& material : made.written_) {
        const mx::NodePtr& first = nodes.at(next++);
        const mx::NodePtr second = surfaced(material) && material.volume ? nodes.at(next++) : first;
        Network network{ .material = material.name, .named = first->getName() };
        std::map<std::string, std::size_t> places;
        for (const auto& [node, input, terminal] : { std::tuple(first, "surfaceshader", &network.surface),
                 std::tuple(first, "displacementshader", &network.displacement), std::tuple(second, VOLUME, &network.volume) }) {
            const mx::InputPtr named = node->getInput(input);
            if (const mx::NodePtr shader = named ? named->getConnectedNode() : nullptr) {
                *terminal = add(shader, &network, &places);
            }
        }
        made.networks_.push_back(std::move(network));
    }
    return made;
}

const std::vector<Networks::Network>& Networks::all() const noexcept {
    return networks_;
}

const std::vector<std::string>& Networks::faults() const noexcept {
    return faults_;
}

std::expected<std::string, v3d::type::Failure> Networks::text() const {
    const std::expected<mx::DocumentPtr, v3d::type::Failure>& definitions = scene::look::libraries();
    if (!definitions) {
        return std::unexpected(definitions.error());
    }
    std::expected<std::string, v3d::type::Failure> text = v3d::material::materialx::writeText(written_, *definitions);
    if (!text) {
        return text;
    }
    // MaterialX holds a volume on a material node of its own. moya reads one material node, and
    // takes a volumeshader on it, so a node with a surface names its volume's shader too
    for (const Network& network : networks_) {
        if (!network.volume || (!network.surface && !network.displacement)) {
            continue;
        }
        const std::size_t begins = text->find("<surfacematerial name=\"" + network.named + "\"");
        const std::size_t ends = begins == std::string::npos ? begins : text->find('>', begins);
        if (ends == std::string::npos) {
            return v3d::type::fail("the document has no material " + network.named + " to give its volume to");
        }
        text->insert(ends + 1U, "\n    <input name=\"" + std::string(VOLUME) + "\" type=\"" + VOLUME + "\" nodename=\"" + network.nodes[*network.volume].name + "\" />");
    }
    return text;
}

std::expected<void, v3d::type::Failure> Networks::write(const std::string& file) const {
    if (!faults_.empty()) {
        return v3d::type::fail(faults_.front());
    }
    const std::expected<std::string, v3d::type::Failure> document = text();
    if (!document) {
        return std::unexpected(document.error());
    }
    std::ofstream stream(file);
    stream << *document;
    stream.close();
    if (!stream) {
        return v3d::type::fail("could not write " + file);
    }
    return {};
}

};  // namespace v3d::editor::render
