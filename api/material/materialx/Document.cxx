/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Libraries.h>
#include <api/material/Shader.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Exception.h>
#include <MaterialXFormat/XmlIo.h>

#include <expected>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>

#include "internal/Reader.h"
#include "internal/Writer.h"

namespace v3d::material::materialx {

namespace {

namespace mx = MaterialX;

/**
 * Take out of a shader's or a node's inputs those its definition does not declare, noting each.
 **/
void dropUndeclared(const mx::ConstDocumentPtr& libraries, const std::string& definition, const std::string& material, std::map<std::string, Input>* inputs,
    std::vector<std::string>* notes) {
    const mx::NodeDefPtr def = libraries->getNodeDef(definition);
    if (!def) {
        return;
    }
    std::erase_if(*inputs, [&](const auto& input) {
        if (def->getActiveInput(input.first)) {
            return false;
        }
        notes->push_back("material " + material + "'s input " + input.first + " is not one " + definition + " has, and is left out");
        return true;
    });
}

};  // namespace

std::expected<MaterialX::DocumentPtr, v3d::type::Failure> write(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries) {
    mx::DocumentPtr document = mx::createDocument();
    document->setDataLibrary(libraries);
    for (const Material& material : materials) {
        if (std::expected<void, v3d::type::Failure> written = internal::writeMaterial(document, libraries, material); !written) {
            return std::unexpected(written.error());
        }
    }
    return document;
}

Read read(const MaterialX::ConstDocumentPtr& document) {
    return internal::readDocument(document);
}

Read onOpenPbr(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries) {
    Read out;
    for (Material material : materials) {
        for (std::optional<Shader>* shader : { &material.surface, &material.displacement, &material.volume }) {
            if (*shader) {
                dropUndeclared(libraries, (*shader)->definition, material.name, &(*shader)->inputs, &out.notes);
            }
        }
        for (auto& [name, node] : material.nodes) {
            dropUndeclared(libraries, node.definition, material.name, &node.inputs, &out.notes);
        }
        Material made;
        const std::expected<mx::DocumentPtr, v3d::type::Failure> document = write({ material }, libraries);
        if (document) {
            Read one = read(*document);
            if (!one.materials.empty()) {
                made = std::move(one.materials.front());
            }
            out.notes.insert(out.notes.end(), one.notes.begin(), one.notes.end());
            out.translated.insert(out.translated.end(), one.translated.begin(), one.translated.end());
        } else {
            out.notes.push_back(document.error().describe() + ", so the material has no surface");
        }
        // writing changes a name MaterialX cannot hold, and reading gives a new id
        made.name = material.name;
        made.id = material.id;
        out.materials.push_back(std::move(made));
    }
    return out;
}

Read onOpenPbr(const std::vector<Material>& materials, const boost::filesystem::path& libraries) {
    if (materials.empty()) {
        return {};
    }
    const std::expected<mx::DocumentPtr, v3d::type::Failure> document = readLibraries(libraries);
    if (document) {
        return onOpenPbr(materials, mx::ConstDocumentPtr(*document));
    }
    Read out;
    out.notes.push_back("the materials have no surface, since MaterialX's libraries cannot be read: " + document.error().describe());
    for (const Material& material : materials) {
        Material made;
        made.name = material.name;
        made.id = material.id;
        out.materials.push_back(std::move(made));
    }
    return out;
}

std::expected<std::string, v3d::type::Failure> writeText(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries) {
    const std::expected<mx::DocumentPtr, v3d::type::Failure> document = write(materials, libraries);
    if (!document) {
        return std::unexpected(document.error());
    }
    return mx::writeToXmlString(*document);
}

std::expected<Read, v3d::type::Failure> readText(const std::string& text, const MaterialX::ConstDocumentPtr& libraries) {
    const mx::DocumentPtr document = mx::createDocument();
    try {
        mx::readFromXmlString(document, text);
    } catch (const mx::Exception& error) {
        return v3d::type::fail(error.what());
    }
    document->setDataLibrary(libraries);
    return read(document);
}

};  // namespace v3d::material::materialx
