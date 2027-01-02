/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::image::production::layer {

/**
 * How much of a layer or a group shows at each pixel, which its alpha is to be multiplied by.
 *
 * - place is where the pixels' top left corner lies on the canvas, which can be outside it.
 * - pixels is a grey image of the file's channel type, where the largest value shows the layer in
 *   full. It is null when the mask has one value everywhere.
 * - outside is the mask's value beyond its pixels, from 0 to 1.
 * - enabled is whether the paint program applies the mask.
 **/
struct Mask {
    glm::ivec2 place { 0 };
    boost::shared_ptr<Image> pixels;
    float outside { 0.0F };
    bool enabled { true };
};

};  // namespace v3d::image::production::layer
