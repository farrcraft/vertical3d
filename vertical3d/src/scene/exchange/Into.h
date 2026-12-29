/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Timeline.h>

#include <functional>
#include <optional>
#include <string>

#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange {

/**
 * What an import is made to fit: the timeline its keys go on, and the unit its lengths are in. It
 * also says which clip of a figure is read, and how the images a figure shows are measured.
 **/
struct Into final {
    /**
     * How large an image is in pixels, or nothing for one that cannot be read. It is given the name
     * a rig has for a texture: a file by its whole path, or an image of the interchange scene by
     * the image's name.
     **/
    using Measure = std::function<std::optional<glm::uvec2>(const std::string& texture)>;

    float rate = Timeline::DEFAULT_RATE;  /**< the frames a second of the timeline the keys go on **/
    double metres = 1.0;                  /**< how many metres one unit of the scene is **/
    std::string clip{};                   /**< the clip that keys the figures, or empty for the first of each **/
    Measure measure{};                    /**< without it no image can be read **/
};

};  // namespace v3d::editor::scene::exchange
