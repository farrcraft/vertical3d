/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/texture/Options.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Node.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace v3d::moya::material::internal {

/** A material's network as MaterialX holds it, and what reading it left out and why. **/
struct Network {
    MaterialX::DocumentPtr document;

    /** The node of the material's terminal being compiled, or none. **/
    MaterialX::NodePtr terminal;

    std::vector<std::string> reports;

    /** Where the scene finds its textures, which a group of OSL shaders reads the shapes of. **/
    texture::Options textures;

    /**
     * An OSL node of a network: the shader it runs, the scene's name for it, and a value for
     * each of the shader's parameters its primvars give. Its MaterialX node is of a definition
     * the network makes for the shader. That definition's inputs and outputs are the parameters
     * a connection can carry.
     **/
    struct OslNode {
        v3d::moya::osl::Shader shader;
        std::string name;
        std::vector<v3d::moya::osl::Description::Value> values;
    };

    /** Each OSL node of the network, by its MaterialX node's name. **/
    std::map<std::string, OslNode> osl;

    /** Reports a message, once however often it is given. **/
    void report(const std::string & message) {
        if (std::find(reports.begin(), reports.end(), message) == reports.end()) {
            reports.push_back(message);
        }
    }
};

};  // namespace v3d::moya::material::internal
