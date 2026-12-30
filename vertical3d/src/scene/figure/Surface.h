/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Look.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::figure {

/**
 * One drawn part of a figure as a mesh and a material.
 *
 * Every part of a figure lies in the figure's plane. The order says which is in front, from either
 * side, and distance does not. A part that folds over itself shows its later triangle.
 **/
struct Surface final {
    std::int64_t figure = 0;                /**< the figure item's document id **/
    std::int32_t order = 0;                 /**< the slot's place in the draw order, the back being 0 **/
    std::string owner;                      /**< the figure's name **/
    std::string slot;                       /**< the slot's name, unique in the figure **/

    std::vector<glm::vec3> points{};        /**< in the world **/
    std::vector<glm::vec2> uvs{};           /**< one for each point, on the whole image, with v running up **/
    std::vector<std::uint32_t> indices{};   /**< three a triangle, in the order they are drawn **/

    /**
     * Whether it is seen and lights nothing. It is so for every part of a figure that shows its own
     * colours, and for an additive or a screen part of any figure.
     **/
    bool lightless = false;

    boost::shared_ptr<const Look> look;     /**< the same one for every part of the same paint **/

    bool operator==(const Surface& other) const = default;
};

};  // namespace v3d::editor::scene::figure
