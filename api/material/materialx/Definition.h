/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Port.h"

namespace v3d::material::materialx {

/**
 * A node's definition in MaterialX's libraries, as plain data that names no MaterialX.
 *
 * name is what a material::Node or a material::Shader holds, such as ND_noise3d_color3. category is
 * the kind of node, such as noise3d, which has a definition for each choice of types. group is the
 * family MaterialX puts it in, such as procedural3d.
 *
 * terminal is surface, displacement or volume for a definition whose output is a shader for one of
 * a material's terminals, and empty for any other. inputs and outputs are those of a type a
 * material holds, in the definition's order. completeInputs and completeOutputs say whether that
 * is every one.
 **/
struct Definition {
    std::string name {};
    std::string category {};
    std::string group {};
    std::string version {};
    std::string terminal {};
    std::vector<Port> inputs {};
    std::vector<Port> outputs {};
    bool completeInputs = true;
    bool completeOutputs = true;

    /**
     * What tells the definition from the others of its category, such as color3 or vector3FA: what
     * its name has after the category. It is the whole name when the name does not hold it.
     **/
    std::string signature() const;

    /** The input or the output of a name, or null for a name it does not have. **/
    const Port* input(std::string_view called) const;
    /** An empty name is the definition's only output. **/
    const Port* output(std::string_view called) const;
};

};  // namespace v3d::material::materialx
