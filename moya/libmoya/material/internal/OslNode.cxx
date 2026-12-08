/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/internal/OslNode.h>

#include <api/type/Failure.h>
#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Parameter.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/scene/Value.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <set>
#include <string>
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

/** How many elements a parameter takes, or nothing for an array of any length. **/
std::optional<std::size_t> elementsOf(const osl::Parameter & parameter) {
    if (parameter.length == osl::kAnyLength) {
        return std::nullopt;
    }
    return parameter.length == 0 ? 1U : static_cast<std::size_t>(parameter.length);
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

void readOsl(Network & network, const scene::Scene & scene, const scene::Handle & handle) {
    const std::string & name = scene.name(handle);
    const std::string shader = scene.value(handle, "shader").stringArray().front();
    const std::vector<std::string> directories = scene::directoriesOf(scene::option(scene, "shaderSearchPath").stringArray().front());
    const std::optional<boost::filesystem::path> file = oslFile(shader, directories);
    if (!file) {
        network.report("shader " + name + " names the OSL shader " + shader + ", which is not found on the shader search path, so it is left out of its material");
        return;
    }
    const std::expected<osl::Library, v3d::type::Failure> & loaded = osl::Library::installed();
    if (!loaded) {
        network.report("shader " + name + " is an OSL shader moya cannot read, because " + loaded.error().reason + ", so it is left out of its material");
        return;
    }
    const std::expected<osl::Shader, v3d::type::Failure> read = osl::read(*loaded, *file);
    if (!read) {
        network.report("shader " + name + "'s OSL shader is not read, because " + read.error().reason + ", so it is left out of its material");
        return;
    }
    for (const scene::Declaration & declaration : scene.primvars(handle)) {
        const osl::Parameter * parameter = read->parameter(declaration.name);
        if (parameter == nullptr) {
            network.report("shader " + name + "'s " + declaration.name + " is not a parameter of OSL's " + read->name + ", so it is left out");
        } else if (parameter->output) {
            network.report("shader " + name + "'s " + declaration.name + " is an output of OSL's " + read->name + ", so it is left out");
        } else if (!takes(*parameter, declaration, scene.value(handle, declaration.name))) {
            network.report("shader " + name + "'s " + declaration.name + " is not a " + parameter->written() + ", so it is left out");
        }
    }
    network.report("shader " + name + " is OSL's " + read->name + " from " + read->file.string() + ", which moya does not run, so it is left out of its material");
}

};  // namespace v3d::moya::material::internal
