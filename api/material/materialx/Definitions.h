/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/material/Output.h>
#include <api/material/Type.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Definition.h"
#include "Port.h"

namespace v3d::material::materialx {

/**
 * The node definitions of MaterialX's libraries, read once as plain data, for an editor that lists
 * them and draws a node's inputs and outputs.
 **/
class Definitions final {
 public:
    /**
     * @param libraries the libraries readLibraries() gives
     **/
    explicit Definitions(const MaterialX::ConstDocumentPtr& libraries);

    /** The definition of a name, or null for one the libraries do not hold. **/
    const Definition* find(std::string_view name) const;

    /**
     * The definitions a pattern can be made of: those whose every output is of a type a material
     * holds, but for the translations of surfaces. They are in order of their groups, their
     * categories and then their names.
     **/
    std::vector<const Definition*> patterns() const;

    /**
     * The definitions of the shaders for a terminal, surface, displacement or volume, by name. One
     * with an input of a type a material does not hold, such as a mix of two shaders, is left out.
     **/
    std::vector<const Definition*> shaders(std::string_view terminal) const;

    /**
     * What an output of one of a material's nodes is, or null when the material has no such node or
     * the node's definition no such output.
     **/
    const Port* outputOf(const Material& material, const Output& output) const;

 private:
    static Definition read(const MaterialX::NodeDefPtr& def);
    static Port read(const MaterialX::InputPtr& input, Type type);

    std::map<std::string, Definition, std::less<>> all_;
};

};  // namespace v3d::material::materialx
