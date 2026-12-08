/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>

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
 * Reads a scene's node of language `osl`: finds its shader on the options' shaderSearchPath, as
 * oslFile() says, reads it through moya_osl, and checks each of the node's primvars against the
 * shader's parameters. Each primvar the shader has no input of, or that takes() refuses, is
 * reported. A shader that is not found, or not read, is reported with the reason. moya does not
 * run OSL, so the node is left out of its material in every case, and reported.
 **/
void readOsl(Network & network, const scene::Scene & scene, const scene::Handle & handle);

};  // namespace v3d::moya::material::internal
