/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * A rectangle that shows an image, standing on its slot's joint.
 *
 * Its size is its own, in the scene's unit, and does not follow the image's pixels. It can hold a
 * sequence of images, of which it shows one at rest.
 **/
struct Region final {
    glm::vec2 translation{ 0.0F };          /**< the centre, in the joint's space **/
    float rotation = 0.0F;                  /**< in degrees, counter-clockwise **/
    glm::vec2 scale{ 1.0F };
    glm::vec2 size{ 1.0F };                 /**< the width and the height before the scale **/
    glm::vec4 colour{ 1.0F };               /**< multiplied by the slot's, in straight RGBA **/
    std::vector<std::int64_t> images;       /**< the id of each image::Part of the sequence, which is often one **/
    std::size_t shown = 0;                  /**< the index into images of the one shown at rest **/

    bool operator==(const Region& other) const = default;

    /**
     * @return whether every number is finite, the size is above zero on both axes, and there is an
     *         image to show
     **/
    bool valid() const noexcept;
};

};  // namespace v3d::editor::scene::item::flat
