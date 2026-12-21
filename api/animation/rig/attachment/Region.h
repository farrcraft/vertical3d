/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Images.h>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

/**
 * What a cut-out rig's slots show: regions and meshes that are drawn, and clipping polygons,
 * bounding boxes, points and paths that are not.
 **/
namespace v3d::animation::rig::attachment {

/**
 * A rectangle of an image, standing on the slot's joint.
 **/
struct Region final {
    glm::vec2 translation{ 0.0F };  /**< the centre, in the joint's space **/
    float rotation{ 0.0F };
    glm::vec2 scale{ 1.0F };
    glm::vec2 size{ 1.0F };         /**< the width and height before scale **/
    glm::vec4 colour{ 1.0F };       /**< multiplied by the slot's **/
    Images images;
};

};  // namespace v3d::animation::rig::attachment
