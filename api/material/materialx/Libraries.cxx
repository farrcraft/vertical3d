/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Libraries.h"

#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Exception.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXFormat/File.h>
#include <MaterialXFormat/Util.h>
#include <MaterialXFormat/XmlIo.h>

#include <algorithm>
#include <expected>
#include <format>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/exception.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>

#include "internal/TranslationGraphs.h"

namespace v3d::material::materialx {

namespace {

namespace mx = MaterialX;

/**
 * Every .mtlx file under a directory, in a fixed order so that every run reads them alike, or why
 * there are none to read.
 **/
std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> documentsUnder(const boost::filesystem::path& directory) {
    std::vector<boost::filesystem::path> files;
    try {
        if (!boost::filesystem::is_directory(directory)) {
            return v3d::type::fail("MaterialX's standard libraries are not in " + directory.string());
        }
        for (const boost::filesystem::directory_entry& entry : boost::filesystem::recursive_directory_iterator(directory)) {
            if (entry.status().type() == boost::filesystem::regular_file && entry.path().extension() == ".mtlx") {
                files.push_back(entry.path());
            }
        }
    } catch (const boost::filesystem::filesystem_error& error) {
        return v3d::type::fail("MaterialX's standard libraries in " + directory.string() + " cannot be listed: " + error.what());
    }
    std::ranges::sort(files);
    return files;
}

/** Whether an input of a type can be fed by a texture or a mesh's attribute. **/
bool varies(const std::string& type) {
    return type == "float" || type == "color3" || type == "color4" || type == "vector2" || type == "vector3" || type == "vector4";
}

/** The type of an output of a node, or empty when the node's definition has no such output. **/
std::string outputType(const Material& material, const Output& output, const mx::ConstDocumentPtr& libraries) {
    const auto node = material.nodes.find(output.node);
    if (node == material.nodes.end()) {
        return {};
    }
    const mx::NodeDefPtr def = libraries->getNodeDef(node->second.definition);
    if (!def) {
        return {};
    }
    const std::vector<mx::OutputPtr> outputs = def->getActiveOutputs();
    if (output.output.empty()) {
        return outputs.size() == 1 ? outputs.front()->getType() : std::string();
    }
    const mx::OutputPtr named = def->getActiveOutput(output.output);
    return named ? named->getType() : std::string();
}

/** Reports what a definition finds wrong with the inputs set on a shader or a node. **/
void checkInputs(const Material& material, const std::string& where, const mx::NodeDefPtr& def, const std::map<std::string, Input>& inputs,
    const mx::ConstDocumentPtr& libraries, std::vector<std::string>& out) {
    for (const auto& [name, input] : inputs) {
        const std::string at = std::format("{} input {}", where, name);
        const mx::InputPtr declared = def->getActiveInput(name);
        if (!declared) {
            out.push_back(std::format("{} is not an input of {}", at, def->getName()));
            continue;
        }
        const std::string& type = declared->getType();
        if (const Constant* constant = std::get_if<Constant>(&input)) {
            if (nameOf(constant->type) != type) {
                out.push_back(std::format("{} is a {}, and {}'s is a {}", at, nameOf(constant->type), def->getName(), type));
            }
        } else if (const Output* output = std::get_if<Output>(&input)) {
            if (!material.nodes.contains(output->node)) {
                continue;
            }
            const std::string given = outputType(material, *output, libraries);
            if (given.empty()) {
                out.push_back(std::format("{} reads an output node {}'s definition does not have", at, output->node));
            } else if (given != type) {
                out.push_back(std::format("{} is a {}, and reads a {} from node {}", at, type, given, output->node));
            }
        } else if (!varies(type)) {
            out.push_back(std::format("{} is a {}, which no texture or attribute gives", at, type));
        }
    }
}

void checkShader(const Material& material, const Shader& shader, const std::string& terminal, const mx::ConstDocumentPtr& libraries, std::vector<std::string>& out) {
    const std::string where = "material " + material.name + "'s " + terminal;
    const mx::NodeDefPtr def = libraries->getNodeDef(shader.definition);
    if (!def) {
        out.push_back(where + "'s definition " + shader.definition + " is not in MaterialX's libraries");
        return;
    }
    if (def->getType() != terminal + "shader") {
        out.push_back(where + "'s definition " + shader.definition + " gives a " + def->getType() + ", not a " + terminal + "shader");
    }
    checkInputs(material, where, def, shader.inputs, libraries, out);
}

};  // namespace

std::expected<MaterialX::DocumentPtr, v3d::type::Failure> readLibraries(const boost::filesystem::path& directory) {
    const std::expected<std::vector<boost::filesystem::path>, v3d::type::Failure> files = documentsUnder(directory);
    if (!files) {
        return std::unexpected(files.error());
    }
    mx::DocumentPtr document = mx::createDocument();
    const mx::FileSearchPath searchPath(mx::FilePath(directory.string()));
    for (const boost::filesystem::path& file : *files) {
        try {
            mx::loadLibrary(mx::FilePath(file.string()), document, searchPath);
        } catch (const mx::Exception& error) {
            return v3d::type::fail(file.string() + " is not a valid MaterialX document: " + error.what());
        }
    }
    // the translations onto OpenPBR of the surface shaders MaterialX ships none for
    const mx::DocumentPtr translations = mx::createDocument();
    mx::readFromXmlString(translations, internal::translationGraphs());
    document->importLibrary(translations);
    return document;
}

std::vector<std::string> check(const Material& material, const MaterialX::ConstDocumentPtr& libraries) {
    std::vector<std::string> out;
    if (material.surface) {
        checkShader(material, *material.surface, "surface", libraries, out);
    }
    if (material.displacement) {
        checkShader(material, *material.displacement, "displacement", libraries, out);
    }
    if (material.volume) {
        checkShader(material, *material.volume, "volume", libraries, out);
    }
    for (const auto& [name, node] : material.nodes) {
        const std::string where = "material " + material.name + "'s node " + name + "'s";
        const mx::NodeDefPtr def = libraries->getNodeDef(node.definition);
        if (!def) {
            out.push_back(where + " definition " + node.definition + " is not in MaterialX's libraries");
            continue;
        }
        checkInputs(material, where, def, node.inputs, libraries, out);
    }
    return out;
}

};  // namespace v3d::material::materialx
