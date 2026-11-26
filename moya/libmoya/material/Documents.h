/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>

#include <expected>
#include <string>

namespace v3d::moya::material {

class Library;

/**
 * A MaterialX document read from a file, whose node definitions are the library's, so each of
 * its nodes resolves to the definition a material compiled from it would.
 *
 * @return the document, which is never null, or MaterialX's reason the file cannot be read or is
 *         not a MaterialX document
 **/
[[nodiscard]] std::expected<MaterialX::DocumentPtr, v3d::type::Failure> readDocument(const Library & library, const std::string & file);

};  // namespace v3d::moya::material
