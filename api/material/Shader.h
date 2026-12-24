/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <map>
#include <optional>
#include <string>

#include "Input.h"

#include <glm/vec2.hpp>

namespace v3d::material {

/**
 * A shader on one of a material's terminals: its MaterialX definition, the version of the model it
 * implements, and the inputs an artist set, by the definition's names. An input not set takes the
 * definition's default, so an input set to its default is still set. position is where a graph of
 * the material shows the shader, as a pattern node's is.
 **/
struct Shader {
    std::string definition {};
    std::string version {};
    std::map<std::string, Input> inputs {};
    std::optional<glm::vec2> position {};

    bool operator==(const Shader&) const = default;
};

};  // namespace v3d::material
