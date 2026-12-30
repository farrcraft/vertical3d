/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::image::outline {

/**
 * How trace() finds and simplifies the outlines of an image. Every length is in pixels.
 **/
struct Settings final {
    float threshold = 0.0F;     /**< a pixel is painted when its alpha is above this, from 0 to 1 **/
    /**
     * How far an outline may stand off from the painted pixels and their padding. It sets the
     * detail: a larger tolerance gives fewer points, and 0 follows the side of every pixel.
     **/
    float tolerance = 2.0F;
    int padding = 1;            /**< how far the painted area is grown first, or shrunk when below 0 **/
    unsigned int speck = 16;    /**< an island of fewer pixels than this is dropped **/
};

};  // namespace v3d::image::outline
