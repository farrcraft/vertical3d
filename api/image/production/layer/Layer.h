/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/image/production/layer/Attributes.h>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::image::production::layer {

/**
 * One layer of a painting.
 *
 * - place is where the pixels' top left corner lies on the canvas. A layer can start outside the
 *   canvas and reach beyond it.
 * - pixels is an RGBA image of the painting's channel type with a straight alpha. The grey of a
 *   grey file is repeated as red, green and blue, and a layer without transparency is opaque.
 *   Neither the mask nor the opacity is applied. It is null when the layer holds no pixels.
 **/
struct Layer {
    Attributes attributes;
    glm::ivec2 place { 0 };
    boost::shared_ptr<Image> pixels;
};

};  // namespace v3d::image::production::layer
