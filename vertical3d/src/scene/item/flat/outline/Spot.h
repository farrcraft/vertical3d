/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>

namespace v3d::editor::scene::item::flat::outline {

/**
 * One point of an attachment of a figure.
 **/
struct Spot final {
    std::size_t attachment = 0;     /**< an index into the setup's attachments **/
    std::size_t point = 0;          /**< an index into that attachment's points **/

    bool operator==(const Spot& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat::outline
