/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/colour/Inputs.h>
#include <api/colour/Transform.h>
#include <api/material/Material.h>

#include <string>

#include <glm/vec3.hpp>

namespace v3d::editor::render {

/**
 * The colours an sRGB display shows for a material's, encoded as the ui's and the views' colours
 * are. No tone is mapped, so a colour the display can show comes out as itself, and one past its
 * gamut or its white is clamped. A render's picture goes through the configuration's own view
 * instead.
 **/
class DisplayColours final {
 public:
    DisplayColours();
    ~DisplayColours() = default;

    // the conversions read the configuration beside them
    DisplayColours(const DisplayColours&) = delete;
    DisplayColours& operator=(const DisplayColours&) = delete;
    DisplayColours(DisplayColours&&) = delete;
    DisplayColours& operator=(DisplayColours&&) = delete;

    /**
     * @param space the colour's space, as a material::Constant names it. Empty, or a space the
     *        configuration lacks, is the working space
     **/
    glm::vec3 shown(const glm::vec3& colour, const std::string& space);

    /**
     * The base colour of a material's surface, times its base weight.
     *
     * An input that a texture, an attribute or a pattern feeds counts as its default, and so does
     * one that is not set.
     **/
    glm::vec3 baseOf(const v3d::material::Material& material);

 private:
    v3d::colour::Config config_;
    v3d::colour::Inputs inputs_;
    v3d::colour::Transform display_;
};

};  // namespace v3d::editor::render
