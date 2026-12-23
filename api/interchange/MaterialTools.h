/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Composition.h>
#include <api/type/Failure.h>

#include <expected>
#include <functional>
#include <string>

#include <boost/filesystem/path.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange {

/**
 * What a writer writes materials with, beside the scene. A game's build has neither the colour nor
 * the image library these need, so whoever writes the scene gives them.
 *
 * materialx is the directory of MaterialX's standard libraries. convert gives a colour in linear
 * Rec. 709 from one in a space of a name, which is empty for the working space. compose makes a PNG
 * of a composition.
 *
 * Each may be left out. Without convert a colour's numbers are written as they are. Without
 * compose a texture that a file cannot hold as it is is left out, with a note.
 **/
struct MaterialTools {
    using Convert = std::function<std::expected<glm::vec3, v3d::type::Failure>(const glm::vec3& colour, const std::string& space)>;
    using Compose = std::function<std::expected<std::string, v3d::type::Failure>(const v3d::material::Composition& composition)>;

    boost::filesystem::path materialx {};
    Convert convert {};
    Compose compose {};
};

};  // namespace v3d::interchange
