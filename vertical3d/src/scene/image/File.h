/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Id.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include "Part.h"

#include <glm/vec2.hpp>

/**
 * The image files a scene's figures show.
 **/
namespace v3d::editor::scene::image {

/**
 * One image file that figures show, and its parts: the whole image, rectangles of it, or its
 * layers.
 *
 * It holds no pixels. A file that moves or is painted again is changed here, for everything that
 * shows a part of it.
 **/
struct File final {
    v3d::material::Id id;               /**< a UUID, as a material's is **/
    std::string name;                   /**< unique among the scene's image files **/

    /**
     * Where the file is, with "/" between directories. It is relative to the project's directory
     * for a file inside it, and whole for any other.
     **/
    std::string path;
    glm::uvec2 size{ 1U };              /**< in pixels, as the file had it when it was last read. The areas are measured in it **/
    float pixelsPerUnit = 100.0F;       /**< what gives a new region its size. A region already made keeps its own **/
    std::vector<Part> parts{};

    bool operator==(const File& other) const = default;

    /**
     * Whether it names a file, its size and its pixels to a unit are above zero, and each part has
     * an id of its own and lies within the size. A layer can reach past the size, and has to have
     * a frame with pixels in it, a PNG named by a path within the project, and no rectangle.
     *
     * @return nothing, or a failure that says what is wrong
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check() const;

    /**
     * Whether a path names a file within a project, from the project's directory. It is not a whole
     * path, and does not climb out with "..". A document moves between platforms, so each of them
     * gives the same answer: a drive letter makes a path a whole one, and "\\" separates
     * directories as "/" does.
     **/
    static bool inProject(const std::string& entry);
};

};  // namespace v3d::editor::scene::image
