/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec4.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * A mesh that shows other images, in a colour of its own, on the shape of another mesh of its
 * figure.
 *
 * It takes the source's geometry and binds, so it follows every change to them. Without binds it
 * starts where the source is in the setup pose, and moves with the joint of its own slot.
 **/
struct LinkedMesh final {
    std::int64_t source = 0;                /**< the id of the attachment, which is a Mesh **/
    glm::vec4 colour{ 1.0F };               /**< multiplied by the slot's, in straight RGBA **/
    std::vector<std::int64_t> images{};     /**< the id of each image::Part of the sequence **/
    std::size_t shown = 0;                  /**< the index into images of the one shown at rest **/

    bool operator==(const LinkedMesh& other) const = default;

    /**
     * @return whether every number is finite and there is an image to show
     **/
    bool valid() const noexcept;
};

};  // namespace v3d::editor::scene::item::flat
