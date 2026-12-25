/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::editor::scene::item::flat {

/**
 * A set of a figure's attachments, which are what its slots can show while it is worn.
 **/
struct Skin final {
    std::int64_t id = 0;                        /**< unique within the document, and never reused in it **/
    std::string name;                           /**< unique within the figure **/
    std::vector<std::int64_t> attachments{};    /**< the id of each, once **/

    bool operator==(const Skin& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat
