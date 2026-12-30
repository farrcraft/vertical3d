/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange {

/**
 * One shape a motion was fitted with: how far it moves each thing, and how much of it there is at
 * each frame, from 0 to 1.
 **/
struct Fitted final {
    /**
     * How far a fit may put each thing from its place. The first things are points, as many as
     * points says, and the rest are normals. Both distances are above 0.
     **/
    struct Allowed final {
        std::size_t points = 0;
        float point = 0.0F;
        float normal = 0.0F;
    };

    std::vector<glm::vec3> offsets;
    std::vector<float> weights;
};

/**
 * Find a few shapes whose sum, each times its weight, is within the distances allowed of every
 * thing at every frame.
 *
 * It takes the directions that hold the most of the motion, as a principal component analysis finds
 * them, and leaves out as many of the least as the distances allow. A direction the motion follows
 * both ways is two shapes, so no weight is below 0.
 *
 * @param frames how far each thing has moved at each frame. Every frame holds as many
 * @return the shapes, those that hold the most of the motion first. There are none when nothing
 *         moves further than is allowed
 **/
std::vector<Fitted> fit(std::vector<std::vector<glm::vec3>> frames, const Fitted::Allowed& allowed);

};  // namespace v3d::editor::scene::exchange
