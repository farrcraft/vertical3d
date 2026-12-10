/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <MaterialXCore/Node.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::osl {
struct Parameter;
};  // namespace v3d::moya::osl

namespace v3d::moya::scene {
class Scene;
struct Handle;
};  // namespace v3d::moya::scene

namespace v3d::moya::material::internal {

/**
 * The file of an OSL node's shader. A shader that ends in .oso or .osl is a file, found as
 * scene::found() finds one. Any other is a name, and its shader is `<name>.osl` or `<name>.oso`
 * in the first of the directories that holds either, the .osl when it holds both. Nothing when no
 * such file exists.
 **/
std::optional<boost::filesystem::path> oslFile(const std::string & shader, const std::vector<std::string> & directories);

/**
 * Whether a primvar's value can be given to an OSL shader's parameter: of the parameter's type,
 * with as many elements as it holds. A colour, a point, a vector and a normal are each given to a
 * parameter of any of the four, as OSL assigns them.
 **/
bool takes(const osl::Parameter & parameter, const scene::Declaration & declaration, const scene::Value & value);

/**
 * The MaterialX type a connection to or from an OSL parameter carries. A float carries `float`,
 * an int `integer` and a colour `color3`. A point, a vector and a normal carry `vector3`, and a
 * matrix `matrix44`. Empty for an array, a string, a closure and a structure, which no
 * connection carries.
 **/
std::string carried(const osl::Parameter & parameter);

/**
 * Adds a scene's node of language `osl` to a network: finds its shader on the options'
 * shaderSearchPath, as oslFile() says, reads it through moya_osl, and checks each of the node's
 * primvars against the shader's parameters. Each primvar the shader has no input of, or that
 * takes() refuses, is reported and left out, and each other gives its parameter's value. A
 * shader that is not found, or not read, is reported with the reason, and adds nothing.
 * A shader that calls texture3d() or environment() is reported, since each call reads nothing
 * moya holds.
 *
 * The node is of a definition the network's document holds for it alone, whose inputs and
 * outputs are the shader's parameters a connection can carry, as carried() names their types.
 * Each output's default is the shader's. The network keeps the node and its shader in its osl
 * nodes. A shader with no such output is reported, and adds nothing.
 *
 * A node that is a material's surface is a surface shader, whose closures make the material's
 * BSDF. Its definition's inputs are the shader's inputs a connection can carry, and its one output
 * is a surfaceshader. A node that is a material's displacement is a displacement shader in the
 * same way, whose one output is a displacementshader. A node that is a material's volume is read
 * and checked, then reported and left out.
 *
 * @param terminal the terminal the node is, `surface`, `displacement` or `volume`, or empty for a
 *        node that feeds another
 * @return the node, or null when it adds nothing
 **/
MaterialX::NodePtr addOsl(Network & network, const scene::Scene & scene, const scene::Handle & handle, const std::string & terminal);

};  // namespace v3d::moya::material::internal
