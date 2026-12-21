/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <MaterialXCore/Document.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::material::materialx {

/**
 * MaterialX's standard libraries, read from a directory that holds MaterialX's own folders such
 * as stdlib, pbrlib and bxdf, with the translations onto OpenPBR Surface that translatorOf()
 * names and MaterialX does not ship.
 *
 * Every .mtlx file under the directory is read, in the order of their paths. The definitions
 * therefore depend on no MaterialX install and no search path in the environment. The document is
 * the caller's, which can import more definitions into it.
 *
 * @return the libraries, or why there are none: the directory is missing or cannot be listed, or a
 *         file in it is not a valid MaterialX document
 **/
[[nodiscard]] std::expected<MaterialX::DocumentPtr, v3d::type::Failure> readLibraries(const boost::filesystem::path& directory);

/**
 * What MaterialX's definitions find wrong with a material, as a sentence for each fault, or
 * nothing when they find none. material::check() reports what needs no definitions, and these do
 * not repeat it.
 *
 * Each of these is reported:
 *
 * - a shader or a node whose definition the libraries do not hold;
 * - a shader whose definition is not of its terminal's type;
 * - an input its definition does not declare;
 * - a constant of another type than the declared input's;
 * - a texture or an attribute on an input that is not a number, a colour or a vector;
 * - an output a node's definition does not have, or of another type than the input it feeds.
 **/
std::vector<std::string> check(const Material& material, const MaterialX::ConstDocumentPtr& libraries);

};  // namespace v3d::material::materialx
