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
 * A set of a figure's attachments, which are what its slots can show while the figure wears it.
 **/
struct Skin final {
    std::int64_t id = 0;                        /**< unique within the document, and never reused in it **/
    std::string name;                           /**< unique within the figure **/
    std::vector<std::int64_t> attachments{};    /**< the id of each, once **/

    /**
     * The document id of each joint it owns, once. A joint some skin owns is there only while the
     * figure wears one that does, and so is all beneath it.
     **/
    std::vector<std::int64_t> joints{};

    bool operator==(const Skin& other) const = default;
};

};  // namespace v3d::editor::scene::item::flat
