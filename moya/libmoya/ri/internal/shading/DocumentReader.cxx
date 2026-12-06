/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/ri/internal/shading/DocumentReader.h>

#include <api/type/Failure.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>

#include <glm/gtc/type_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::ri::internal::shading {

namespace {

namespace mx = MaterialX;

/** The floats of a matrix44. **/
constexpr std::size_t kMatrixFloats = 16;

/** The comma-separated numbers of a MaterialX value, or none when one is not a number. **/
std::vector<float> numbersOf(const std::string & text) {
    std::vector<float> out;
    std::stringstream stream(text);
    std::string part;
    while (std::getline(stream, part, ',')) {
        try {
            out.push_back(std::stof(part));
        } catch (const std::exception &) {
            return {};
        }
    }
    return out;
}

};  // namespace

DocumentReader::DocumentReader(scene::Scene & scene, Objects & made, boost::filesystem::path directory) :
    graph_(&scene, &made), directory_(std::move(directory)) {
}

std::expected<scene::Handle, v3d::type::Failure> DocumentReader::nodeOf(const mx::NodePtr & node) {
    const auto found = nodes_.find(node->getNamePath());
    if (found != nodes_.end()) {
        return found->second;
    }
    const mx::NodeDefPtr def = node->getNodeDef();
    const scene::Handle out = graph_.node(node->getName(), def ? def->getName() : node->getCategory(), "materialx");
    nodes_.emplace(node->getNamePath(), out);
    for (const mx::InputPtr & input : node->getInputs()) {
        const std::optional<Upstream> from = upstream(input);
        if (from) {
            const std::expected<scene::Handle, v3d::type::Failure> source = nodeOf(from->node);
            if (!source) {
                return source;
            }
            graph_.connect(from->node->getName() + " to " + input->getName() + " of " + node->getName(), *source, from->output, out, input->getName());
            continue;
        }
        const mx::InputPtr interface = input->hasInterfaceName() ? input->getInterfaceInput() : nullptr;
        const std::optional<scene::Value> value = valueOf(interface ? interface : input, input->getType());
        if (!value) {
            continue;
        }
        // a type of up to four floats that is not an array, such as a vector3, is one element
        const bool element = value->type() == scene::Type::Float && !input->getType().ends_with("array") && value->size() <= scene::Declaration::kMostWidth;
        const auto width = element ? static_cast<std::uint32_t>(value->size()) : 1U;
        if (std::expected<void, v3d::type::Failure> taken = graph_.admits(out, input->getName(), *value, width); !taken) {
            return v3d::type::fail("its node " + node->getName() + " has an input moya cannot hold: " + taken.error().reason);
        }
        graph_.input(out, input->getName(), *value, width);
    }
    return out;
}

std::optional<DocumentReader::Upstream> DocumentReader::upstream(const mx::InputPtr & input) {
    if (input->hasInterfaceName()) {
        const mx::InputPtr outer = input->getInterfaceInput();
        return outer && outer != input ? upstream(outer) : std::nullopt;
    }
    if (input->hasNodeGraphString()) {
        const mx::NodeGraphPtr graph = input->getDocument()->getNodeGraph(input->getNodeGraphString());
        if (!graph || graph->getOutputs().empty()) {
            return std::nullopt;
        }
        const mx::OutputPtr output = input->hasOutputString() ? graph->getOutput(input->getOutputString()) : graph->getOutputs().front();
        const mx::NodePtr node = output ? output->getConnectedNode() : nullptr;
        if (!node) {
            return std::nullopt;
        }
        return Upstream { .node = node, .output = output->hasOutputString() ? output->getOutputString() : std::string() };
    }
    const mx::NodePtr node = input->getConnectedNode();
    if (!node) {
        return std::nullopt;
    }
    return Upstream { .node = node, .output = input->hasOutputString() ? input->getOutputString() : std::string() };
}

std::optional<scene::Value> DocumentReader::valueOf(const mx::InputPtr & input, const std::string & type) const {
    if (!input->hasValueString()) {
        return std::nullopt;
    }
    const std::string & text = input->getValueString();
    if (type == "string") {
        return scene::Value::string(text);
    }
    if (type == "filename") {
        const boost::filesystem::path path(text);
        return scene::Value::string(text.empty() || path.is_absolute() ? text : (directory_ / path).generic_string(), input->getActiveColorSpace());
    }
    if (type == "boolean") {
        return scene::Value::integer(text == "true" ? 1 : 0);
    }
    const std::vector<float> numbers = numbersOf(text);
    if (numbers.empty()) {
        return std::nullopt;
    }
    if (type == "integer") {
        return scene::Value::integer(static_cast<std::int32_t>(numbers.front()));
    }
    if (type == "float") {
        return scene::Value::number(numbers.front());
    }
    if (type == "color3" && numbers.size() == 3U) {
        return scene::Value::colour(glm::vec3 { numbers[0], numbers[1], numbers[2] }, input->getActiveColorSpace());
    }
    if (type == "matrix44" && numbers.size() == kMatrixFloats) {
        return scene::Value::matrix(glm::make_mat4(numbers.data()));
    }
    return scene::Value::floats(numbers);
}

};  // namespace v3d::moya::ri::internal::shading
