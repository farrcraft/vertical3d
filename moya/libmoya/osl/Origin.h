/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/library/Shape.h>

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::osl {

/**
 * What a group was made of, from which ShadingSystem::again() makes it through another shading
 * system: its description, the text of each layer's shader, and the shape each gettextureinfo()
 * of constant names was given while the group was optimised.
 **/
struct Origin {
    /** The description, whose layers name their shaders as the shading system loaded them. **/
    Description description;

    /** The name and the .oso text of each layer's shader, in the order of the layers. **/
    std::vector<std::pair<std::string, std::string>> shaders;

    /** The shape given for the texture of each name asked of, or nothing for one not found. **/
    std::map<std::string, std::optional<library::Shape>> shapes;
};

};  // namespace v3d::moya::osl
