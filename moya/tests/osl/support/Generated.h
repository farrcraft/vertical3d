/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>

#include <map>
#include <string>

#include <boost/filesystem/path.hpp>

/** MaterialX's own OSL, written by MaterialX's OSL generator as LibsToOso writes it. **/
namespace v3d::moya::tracing::osl {

/**
 * MaterialX's OSL for one node definition: a shader of one node of the definition, through
 * MaterialX's OSL generator.
 **/
struct Generated {
    /** The .osl file, in data_out/materialx_osl/ beside the suite. **/
    boost::filesystem::path file;

    /** The name of the shader's parameter for each input of the definition, and for its output. **/
    std::map<std::string, std::string> parameters;
    std::string output;
};

/**
 * MaterialX's libraries as installed: the definitions, their graphs and each generator's
 * implementations.
 **/
const MaterialX::DocumentPtr & libraries();

/**
 * Writes MaterialX's OSL for a node definition to its file. A node's shader gives its output alone.
 * A surface's sets Ci to its closures, its emission and its transparency, as a renderer reads a
 * surface.
 **/
Generated generated(const MaterialX::NodeDefPtr & definition, bool surface = false);

};  // namespace v3d::moya::tracing::osl
