/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/render/realtime/resource/Handle.h>

#include <cstdint>
#include <span>
#include <vector>

#include "DepthOrder.h"
#include "World.h"

#include <glm/mat4x4.hpp>

namespace v3d::render::realtime::canvas {

/**
 * Draws a posed cut-out figure's parts on the world canvas.
 *
 * animation::rig::parts() gives what a figure shows, in its draw order and in the figure's own 2D
 * space. This places them in the world and draws each as a picture: a region as a quad, a mesh as
 * a triangle list. Each takes its part's colour, dark colour and blend mode. Parts between a
 * ClipStart and its ClipEnd are cut to the clip's polygon, inside or outside as the part says. A
 * clip whose polygon World::clip() refuses leaves those parts uncut.
 *
 * The figure's 2D space is the plane z = 0 of the matrix that places it. Its x runs right and its
 * y up, as the rig holds them.
 *
 * A part names an image of its rig, and the caller gives the texture of each image, in the order
 * of the rig's images. Several images of one sheet name the same texture, so the parts drawn from
 * it share a batch. A part whose image has no texture in the list is drawn against white.
 *
 * It keeps the vertices and indices it converts between calls, so one kept across frames
 * allocates nothing once it has drawn the largest figure.
 **/
class Figure final {
 public:
    /**
     * Draw a figure's parts on a canvas in their draw order, through the canvas's current
     * transform and tint. Any clip left open on the canvas is closed first, and the figure's
     * last clip is closed after it.
     *
     * @param parts what the figure shows, from animation::rig::parts()
     * @param textures the texture of each of the rig's images
     * @param place puts the figure's 2D space in the world
     * @param canvas what the parts are added to
     **/
    void draw(std::span<const animation::rig::Part> parts, std::span<const resource::TextureHandle> textures, const glm::mat4& place,
        World* canvas);

    /**
     * Add a figure's parts to a depth order as one group under a key, so that the figure sorts
     * as one item and keeps its draw order wherever it lands. A group left open on the order is
     * closed first, and the figure's group is closed after it.
     *
     * @param key how far away the figure is, in whatever measure the caller sorts by
     * @param parts what the figure shows, from animation::rig::parts()
     * @param textures the texture of each of the rig's images
     * @param place puts the figure's 2D space in the world
     * @param order what the parts are added to
     **/
    void draw(float key, std::span<const animation::rig::Part> parts, std::span<const resource::TextureHandle> textures,
        const glm::mat4& place, DepthOrder* order);

 private:
    /**
     * Fill points_ and indices_ with a part's vertices placed in the world.
     *
     * @return false when the part has no vertices, or a uv or an index is missing
     **/
    bool convert(const animation::rig::Part& part, const glm::mat4& place);

    /**
     * @return the corners of a region, placed in the world from the points convert() filled
     **/
    World::Corners corners() const;

    std::vector<World::Point> points_;
    std::vector<uint32_t> indices_;
};

};  // namespace v3d::render::realtime::canvas
