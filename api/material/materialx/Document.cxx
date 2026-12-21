/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Exception.h>
#include <MaterialXFormat/XmlIo.h>

#include <expected>
#include <string>
#include <vector>

#include "internal/Reader.h"
#include "internal/Writer.h"

namespace v3d::material::materialx {

namespace {

namespace mx = MaterialX;

};  // namespace

std::expected<MaterialX::DocumentPtr, v3d::type::Failure> write(const std::vector<Material>& materials, const MaterialX::ConstDocumentPtr& libraries) {
    const mx::DocumentPtr document = mx::createDocument();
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
