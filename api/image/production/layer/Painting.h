/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/image/production/layer/Attributes.h>
#include <api/image/production/layer/Layer.h>

#include <vector>

#include <glm/vec2.hpp>

namespace v3d::image::production::layer {

/**
 * A layered file: the size of its canvas, what each channel is stored as, and its layers.
 *
 * - layers is from the bottom of the painting to the top.
 * - groups holds each group after the group it is in. A group's layers are next to each other
 *   in layers.
 * - Both are empty for a file that holds only its merged picture, which production::read() reads.
 **/
struct Painting {
    glm::uvec2 size { 0U };
    Image::ChannelType type { Image::ChannelType::Integer8 };
    std::vector<Layer> layers;
    std::vector<Attributes> groups;
};

};  // namespace v3d::image::production::layer
