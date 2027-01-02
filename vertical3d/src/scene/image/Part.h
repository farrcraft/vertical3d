/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "Area.h"
#include "Layer.h"

#include <glm/vec2.hpp>

namespace v3d::editor::scene::image {

/**
 * A part of an image file, which an attachment shows by its id: the whole image, a rectangle of it,
 * or a layer of a painted file. The id stays the same when the file is read again or its part is
 * renamed.
 **/
struct Part final {
    std::int64_t id = 0;            /**< unique within the document, and never reused in it **/
    std::string name;
    std::optional<Area> area{};     /**< the rectangle it is, or none for the whole image or a layer **/
    std::optional<Layer> layer{};   /**< the layer it is, or none for a part of the image itself **/

    bool operator==(const Part& other) const = default;

    /**
     * How many pixels it has.
     * @param file the size of the image file it is a part of
     **/
    glm::uvec2 size(const glm::uvec2& file) const {
        if (layer) {
            return layer->frame.size;
        }
        return area ? area->size : file;
    }
};

};  // namespace v3d::editor::scene::image
