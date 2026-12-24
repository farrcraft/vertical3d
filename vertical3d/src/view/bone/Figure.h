/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>

#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::bone {

/**
 * How one joint is drawn: a ball at the joint and a bone from it to each end.
 *
 * Its sizes follow the length of its bones, so a hand and a whole figure both read.
 **/
struct Figure final {
    /**
     * The radius of the ball, as a share of the longest bone, and in world units for a joint whose
     * bones have no length.
     **/
    static constexpr float BALL = 0.06F;
    /**
     * How far along a bone its widest place is, and how far it reaches to each side there, as
     * shares of the bone.
     **/
    static constexpr float WAIST = 0.1F;

    glm::mat4 world{ 1.0F };        /**< the joint's world matrix **/
    std::vector<glm::vec3> ends{};  /**< where each bone ends, in the world **/
};

/**
 * Draw a joint in lines, in world space.
 *
 * The ball is three rings about the joint's own axes. A bone is a thin octahedron that points from
 * the joint to its end. One of no length is not drawn.
 **/
void draw(const Figure& figure, const glm::vec4& colour, v3d::render::realtime::canvas::Line* canvas);

};  // namespace v3d::editor::view::bone
