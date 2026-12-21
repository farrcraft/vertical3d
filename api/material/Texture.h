/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::material {

/**
 * An image read onto an input.
 *
 * The file may hold `<UDIM>`, which stands for the tile's number from 1001. The colour space is
 * named as a constant's is; empty, a colour image is in the space its file states, or else
 * srgb_rec709_scene, and any other image is data. uvs names the mesh's UV layer, and empty is the
 * first.
 *
 * The UVs are scaled, then turned counter-clockwise by rotation in radians about the origin, then
 * offset, as KHR_texture_transform orders them. The UVs are the material's own, with v running up
 * from the bottom left.
 *
 * A float input reads one channel of the image, and channel says which; All reads the first. Each
 * component read is then multiplied by scale and has bias added.
 *
 * On a normal, as isNormal() names one, the image is a normal map in tangent space, whose
 * components are moved from [0, 1] to [-1, 1]. normalScale scales its x and y, and green says
 * which way its y points: up for OpenGL's convention, down for DirectX's. A normal map takes no
 * channel, scale or bias.
 **/
struct Texture {
    enum class Wrap : std::uint8_t { Repeat, Clamp, Mirror };
    enum class Filter : std::uint8_t { Linear, Closest, Cubic };
    enum class Channel : std::uint8_t { All, Red, Green, Blue, Alpha };
    enum class Green : std::uint8_t { Up, Down };

    std::string file {};
    std::string colourSpace {};
    std::string uvs {};
    Wrap wrapU = Wrap::Repeat;
    Wrap wrapV = Wrap::Repeat;
    Filter filter = Filter::Linear;
    glm::vec2 offset { 0.0F };
    float rotation = 0.0F;
    glm::vec2 uvScale { 1.0F };
    Channel channel = Channel::All;
    glm::vec4 scale { 1.0F };
    glm::vec4 bias { 0.0F };
    float normalScale = 1.0F;
    Green green = Green::Up;

    bool operator==(const Texture&) const = default;
};

};  // namespace v3d::material
