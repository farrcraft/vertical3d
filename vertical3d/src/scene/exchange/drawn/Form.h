/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>
#include <api/interchange/mesh/Influence.h>
#include <vertical3d/src/scene/figure/Cut.h>

#include <cstddef>
#include <optional>
#include <vector>

#include "Frames.h"
#include "Placements.h"

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 * How the points of a part of a figure move, in the figure's space: with a skin, by one placement,
 * or each by itself. It has one of the three.
 **/
struct Form final {
    /**
     * Points that joints weight.
     **/
    struct Skin final {
        /**
         * A joint, by its place in the rig, and the matrix to its space from the points' at the
         * bind.
         **/
        struct Joint final {
            std::size_t joint = 0;
            glm::mat3 bind{ 1.0F };
        };

        std::vector<glm::vec2> points{};
        std::vector<Joint> joints{};
        std::vector<v3d::interchange::mesh::Influences> influences{};   /**< by the places of joints **/
    };

    std::optional<Skin> skin{};
    std::optional<Placements> placements{};
    std::vector<std::vector<glm::vec2>> places{};   /**< every point at each frame, or at one when none moves **/

    /**
     * Find the simplest form that puts every point where it is, at each frame.
     *
     * A part that joints weight has a skin when the joints' nodes stand where the joints do. Any
     * other part follows the joint of its slot, by a placement when the joint is not sheared.
     *
     * @param part its place in the parts of each moment
     * @param cut what is drawn of it
     **/
    static Form of(const Frames::Shown& shown, std::size_t part, const figure::Cut& cut);
};

};  // namespace v3d::editor::scene::exchange::drawn
