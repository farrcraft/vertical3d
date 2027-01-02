/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::evaluation {

/**
 * How the items constraints name are found. Each item is named by its id, and 0 is none.
 **/
struct Lookup final {
    std::function<auto(std::int64_t) -> unsigned int> item{};      /**< the item of a document id **/
    std::function<auto(unsigned int) -> unsigned int> parent{};    /**< the item that one is beneath **/
    std::function<glm::vec3(unsigned int)> tip{};                  /**< where a joint's bone ends, in the joint's own space **/

    /**
     * @return an item, and then each one above it
     **/
    std::vector<unsigned int> upFrom(unsigned int bottom) const;
};

};  // namespace v3d::editor::scene::evaluation
