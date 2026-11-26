/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/Documents.h>

#include <api/type/Failure.h>
#include <moya/libmoya/material/internal/Definitions.h>
#include <moya/libmoya/material/Library.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Exception.h>
#include <MaterialXFormat/File.h>
#include <MaterialXFormat/XmlIo.h>

#include <expected>
#include <string>

namespace v3d::moya::material {

std::expected<MaterialX::DocumentPtr, v3d::type::Failure> readDocument(const Library & library, const std::string & file) {
    MaterialX::DocumentPtr out = MaterialX::createDocument();
    out->setDataLibrary(library.definitions().get());
    try {
        MaterialX::readFromXmlFile(out, MaterialX::FilePath(file));
    } catch (const MaterialX::Exception & error) {
        return v3d::type::fail(error.what());
    }
    return out;
}

};  // namespace v3d::moya::material
