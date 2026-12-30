/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "Picture.h"

namespace v3d::editor::command::figure {

/**
 * What a region is to show.
 **/
struct Showing final {
    std::vector<Picture> pictures{};        /**< its sequence, or none to keep the one it has **/
    std::optional<std::size_t> shown{};     /**< the place in the sequence of the one shown at rest. A new sequence shows its first **/

    /**
     * Whether it takes the size of what it shows, at its file's pixels to a unit. Its size stays
     * otherwise.
     **/
    bool resize = false;
    std::vector<Picture> reread{};          /**< the files of the sequence it has, read again for their size **/
};

};  // namespace v3d::editor::command::figure
