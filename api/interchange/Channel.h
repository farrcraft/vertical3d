/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec4.hpp>

namespace v3d::interchange {

/**
 * The keyed values of one part of one node: its placement, its camera's lens or its light's
 * emission.
 *
 * A value is a vec4 whatever the part, and a part uses as many of its numbers as it needs, from
 * x. A translation or a scale is x, y and z, and a rotation is a quaternion's x, y, z and w. Of a
 * node's camera, Yfov is its yfov, Magnification its magnification and Clipping its near and far
 * distances, as Camera holds them. Of a node's light, Colour is its red, green and blue,
 * Intensity its intensity, and Cone its outer and inner cone, as Light holds them.
 *
 * Step keys hold their value until the next key, and linear keys run straight to it. A linear
 * rotation turns the short way, as a quaternion slerps. Cubic spline keys also carry a tangent
 * on each side, in value per second, and run between two keys as the cubic Hermite curve of
 * the first's out tangent and the second's in tangent.
 **/
struct Channel {
    enum class Path : std::uint8_t { Translation, Rotation, Scale, Yfov, Magnification, Clipping, Colour, Intensity, Cone };
    enum class Interpolation : std::uint8_t { Step, Linear, CubicSpline };

    std::size_t node = 0;
    Path path = Path::Translation;
    Interpolation interpolation = Interpolation::Linear;
    /**
     * The key times in seconds, rising.
     **/
    std::vector<float> times;
    std::vector<glm::vec4> values;
    std::vector<glm::vec4> inTangents;
    std::vector<glm::vec4> outTangents;

    bool operator==(const Channel&) const = default;
};

/**
 * A channel's value at a time in seconds, played as Channel describes its keys.
 *
 * Before the first key the value is the first key's, and after the last key the last key's. A
 * rotation is a unit quaternion at every time: its linear keys are slerped, and its cubic spline
 * is normalised. A channel with no keys gives zero.
 **/
glm::vec4 sample(const Channel& channel, float time);

};  // namespace v3d::interchange
