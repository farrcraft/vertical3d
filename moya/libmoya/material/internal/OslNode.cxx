/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/internal/OslNode.h>

#include <api/type/Failure.h>
#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Parameter.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/scene/Value.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>
#include <MaterialXCore/Value.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>

namespace v3d::moya::material::internal {

namespace {

/** Whether a file is there and is not a directory. **/
bool regular(const boost::filesystem::path & file) {
    boost::system::error_code failed;
    return boost::filesystem::is_regular_file(file, failed);
}

/** A primvar's value as the value of an OSL parameter that takes() it. **/
osl::Description::Value valueOf(const osl::Parameter & parameter, const scene::Value & value) {
    osl::Description::Value out { .name = parameter.name, .type = parameter.type, .length = parameter.length, .floats = {}, .integers = {}, .strings = {} };
    if (parameter.length == osl::kAnyLength) {
        out.length = static_cast<std::int32_t>(value.size());
    }
    switch (value.type()) {
        case scene::Type::Integer:
            out.integers = value.integerArray();
            break;
        case scene::Type::String:
            out.strings = value.stringArray();
            break;
        default:
            out.floats = value.floatArray();
            break;
    }
    return out;
}

/** An output's default as MaterialX writes a value: its numbers, one after another. **/
std::string defaultOf(const osl::Parameter & parameter) {
    std::string out;
    const auto add = [&](const std::string & number) {
        out += out.empty() ? number : ", " + number;
    };
    for (const float number : parameter.floats) {
        add(MaterialX::toValueString(number));
    }
    for (const std::int32_t number : parameter.integers) {
        add(std::to_string(number));
    }
    return out;
}

/** Whether a compiled shader's code holds an operation of a name. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the code, then the operation
bool calls(const std::string & oso, const std::string & operation) {
    // each operation of an .oso is a line that starts with a tab and its name
    const std::string ended[] { operation + "\t", operation + " " };
    return std::ranges::any_of(ended, [&oso](const std::string & each) { return oso.find("\n\t" + each) != std::string::npos; });
}

/** How many elements a parameter takes, or nothing for an array of any length. **/
std::optional<std::size_t> elementsOf(const osl::Parameter & parameter) {
    if (parameter.length == osl::kAnyLength) {
        return std::nullopt;
    }
    return parameter.length == 0 ? 1U : static_cast<std::size_t>(parameter.length);
}

/**
 * Gives a node the value of each of its scene node's inputs that its shader takes, and reports
 * each other input, which is left out.
 **/
void valuesOf(Network & network, const scene::Scene & scene, const scene::Handle & handle, Network::OslNode & node) {
    const std::string & name = node.name;
    for (const scene::Declaration & declaration : scene.primvars(handle)) {
        const osl::Parameter * parameter = node.shader.parameter(declaration.name);
        const scene::Value & value = scene.value(handle, declaration.name);
        if (parameter == nullptr) {
            network.report("shader " + name + "'s " + declaration.name + " is not a parameter of OSL's " + node.shader.name + ", so it is left out");
        } else if (parameter->output) {
            network.report("shader " + name + "'s " + declaration.name + " is an output of OSL's " + node.shader.name + ", so it is left out");
        } else if (!takes(*parameter, declaration, value)) {
            network.report("shader " + name + "'s " + declaration.name + " is not a " + parameter->written() + ", so it is left out");
        } else {
            node.values.push_back(valueOf(*parameter, value));
        }
    }
}

};  // namespace

std::optional<boost::filesystem::path> oslFile(const std::string & shader, const std::vector<std::string> & directories) {
    const boost::filesystem::path named(shader);
    if (named.extension() == ".oso" || named.extension() == ".osl") {
        const std::optional<std::string> file = scene::found(shader, directories);
        return file ? std::optional<boost::filesystem::path>(*file) : std::nullopt;
    }
    for (const std::string & directory : directories) {
        for (const char * extension : { ".osl", ".oso" }) {
            boost::filesystem::path file = boost::filesystem::path(directory) / (shader + extension);
            if (regular(file)) {
                return file;
            }
        }
    }
    return std::nullopt;
}

bool takes(const osl::Parameter & parameter, const scene::Declaration & declaration, const scene::Value & value) {
    static const std::set<std::string> kTriples { "color", "point", "vector", "normal" };
    const std::optional<std::size_t> elements = elementsOf(parameter);
    const std::size_t count = value.size();
    if (elements ? count != *elements : count == 0U) {
        return false;
    }
    switch (value.type()) {
        case scene::Type::Integer:
            return parameter.type == "int";
        case scene::Type::Float:
            return parameter.type == "float" && declaration.width == 1U;
        case scene::Type::String:
            return parameter.type == "string";
        case scene::Type::Colour:
        case scene::Type::Point:
        case scene::Type::Vector:
        case scene::Type::Normal:
            return kTriples.contains(parameter.type);
        case scene::Type::Matrix:
            return parameter.type == "matrix";
        case scene::Type::Handle:
            return false;
    }
    return false;
}

std::string carried(const osl::Parameter & parameter) {
    static const std::map<std::string, std::string> kCarried { { "float", "float" }, { "int", "integer" }, { "color", "color3" }, { "point", "vector3" },
        { "vector", "vector3" }, { "normal", "vector3" }, { "matrix", "matrix44" } };
    const auto found = kCarried.find(parameter.type);
    return parameter.length != 0 || found == kCarried.end() ? std::string() : found->second;
}

MaterialX::NodePtr addOsl(Network & network, const scene::Scene & scene, const scene::Handle & handle, const std::string & terminal) {
    const std::string & name = scene.name(handle);
    const std::string shader = scene.value(handle, "shader").stringArray().front();
    const std::vector<std::string> directories = scene::directoriesOf(scene::option(scene, "shaderSearchPath").stringArray().front());
    const std::optional<boost::filesystem::path> file = oslFile(shader, directories);
    if (!file) {
        network.report("shader " + name + " names the OSL shader " + shader + ", which is not found on the shader search path, so it is left out of its material");
        return nullptr;
    }
    const std::expected<osl::Library, v3d::type::Failure> & loaded = osl::Library::installed();
    if (!loaded) {
        network.report("shader " + name + " is an OSL shader moya cannot read, because " + loaded.error().reason + ", so it is left out of its material");
        return nullptr;
    }
    std::expected<osl::Shader, v3d::type::Failure> read = osl::read(*loaded, *file);
    if (!read) {
        network.report("shader " + name + "'s OSL shader is not read, because " + read.error().reason + ", so it is left out of its material");
        return nullptr;
    }
    Network::OslNode node { .shader = std::move(*read), .name = name, .values = {} };
    for (const char * operation : { "texture3d", "environment" }) {
        if (calls(node.shader.oso, operation)) {
            network.report("shader " + name + "'s OSL shader calls " + operation + "(), which reads nothing moya holds, so each call gives its missing colour");
        }
    }
    valuesOf(network, scene, handle, node);
    if (!terminal.empty() && terminal != "surface" && terminal != "displacement") {
        network.report("shader " + name + " is OSL's " + node.shader.name + " from " + node.shader.file.string() + ", which moya does not run as a material's " +
            terminal + ", so it is left out of its material");
        return nullptr;
    }
    namespace mx = MaterialX;
    // a terminal's one output is its shader, and a pattern's are the shader's outputs
    const bool terminates = !terminal.empty();
    std::string gives = mx::MULTI_OUTPUT_TYPE_STRING;
    if (terminates) {
        gives = terminal == "surface" ? "surfaceshader" : "displacementshader";
    }
    const std::string named = network.document->createValidChildName(name);
    const mx::NodeDefPtr def = network.document->addNodeDef(network.document->createValidChildName("ND_osl_" + named), gives, "osl_" + named);
    for (const osl::Parameter & parameter : node.shader.parameters) {
        const std::string type = carried(parameter);
        if (type.empty() || (terminates && parameter.output)) {
            continue;
        }
        if (!parameter.output) {
            def->addInput(parameter.name, type);
            continue;
        }
        const mx::OutputPtr output = def->addOutput(parameter.name, type);
        output->setAttribute("default", defaultOf(parameter));
    }
    if (!terminates && def->getActiveOutputs().empty()) {
        network.report("shader " + name + " is OSL's " + node.shader.name + ", which has no output a connection can carry, so it is left out of its material");
        network.document->removeNodeDef(def->getName());
        return nullptr;
    }
    const mx::NodePtr out = network.document->addNodeInstance(def, named);
    network.osl.emplace(out->getName(), std::move(node));
    return out;
}

};  // namespace v3d::moya::material::internal
