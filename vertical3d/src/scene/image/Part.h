/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "Area.h"

namespace v3d::editor::scene::image {

/**
 * A part of an image file, which an attachment shows by its id. The id stays the same when the file
 * is read again or its part is renamed.
 **/
struct Part final {
    std::int64_t id = 0;            /**< unique within the document, and never reused in it **/
    std::string name;
    std::optional<Area> area{};     /**< the rectangle it is, or none for the whole image **/

    bool operator==(const Part& other) const = default;
};

};  // namespace v3d::editor::scene::image
