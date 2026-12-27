/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Images.h>

#include <vector>

#include "Shape.h"
#include "Translation.h"

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::figure {

/**
 * What an attachment stands among.
 **/
struct Among final {
    const Translation& made;                /**< with every joint, slot, attachment and image in its place **/
    const std::vector<glm::mat3>& setup;    /**< where each joint stands in the setup pose **/
    Standing standing;                      /**< the joint of the attachment's slot **/
    v3d::animation::rig::attachment::Images images{};   /**< what it shows **/
};

};  // namespace v3d::editor::scene::figure
