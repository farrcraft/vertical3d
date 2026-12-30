/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/filesystem/path.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure {

/**
 * An image file that was read, to be shown by a figure.
 **/
struct Picture final {
    boost::filesystem::path file;   /**< its whole path **/
    glm::uvec2 size{ 1U };          /**< in pixels **/
};

};  // namespace v3d::editor::command::figure
