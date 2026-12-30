/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Hit.h"

#include <api/animation/rig/Part.h>
#include <api/image/Image.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Images.h"
#include "Posed.h"

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::figure {

namespace {

using Part = v3d::animation::rig::Part;

/**
 * The two triangles of a region's four corners.
 **/
constexpr std::array<std::uint16_t, 6> REGION{ 0, 1, 2, 0, 2, 3 };

/**
 * How many corners a triangle has.
 **/
constexpr std::size_t CORNERS = 3;

/**
 * The alpha of a pixel that is there in full.
 **/
constexpr float FULL = 255.0F;

float cross(const glm::vec2& one, const glm::vec2& other) {
    return (one.x * other.y) - (one.y * other.x);
}

/**
 * How much of each corner of a triangle a point is made of, or nothing for a point outside it.
 **/
std::optional<glm::vec3> within(const std::array<glm::vec2, CORNERS>& corners, const glm::vec2& point) {
    const float area = cross(corners[1] - corners[0], corners[2] - corners[0]);
    if (area == 0.0F) {
        return std::nullopt;
    }
    const float second = cross(point - corners[0], corners[2] - corners[0]) / area;
    const float third = cross(corners[1] - corners[0], point - corners[0]) / area;
    const glm::vec3 shares(1.0F - second - third, second, third);
    return shares.x < 0.0F || shares.y < 0.0F || shares.z < 0.0F ? std::nullopt : std::optional(shares);
}

/**
 * Where on its image a part shows at a point, or nothing where the part is not.
 **/
std::optional<glm::vec2> imagePoint(const Part& part, const glm::vec2& point) {
    const std::span<const std::uint16_t> corners = triangles(part);
    // the last triangle of a mesh that folds over itself is the one in front
    for (std::size_t end = corners.size(); end >= CORNERS; end -= CORNERS) {
        const std::array<std::uint16_t, CORNERS> triangle{ corners[end - 3], corners[end - 2], corners[end - 1] };
        const std::optional<glm::vec3> shares =
            within({ part.positions[triangle[0]], part.positions[triangle[1]], part.positions[triangle[2]] }, point);
        if (shares) {
            return (part.uvs[triangle[0]] * shares->x) + (part.uvs[triangle[1]] * shares->y) + (part.uvs[triangle[2]] * shares->z);
        }
    }
    return std::nullopt;
}

/**
 * The alpha of the pixel at a place on an image, from 0 to 1.
 **/
float alphaAt(const v3d::image::Image& image, const glm::vec2& place) {
    if (image.format() != v3d::image::Image::Format::RGBA || image.channelType() != v3d::image::Image::ChannelType::Integer8 || image.size() == 0) {
        return 1.0F;
    }
    const glm::vec2 size(static_cast<float>(image.width()), static_cast<float>(image.height()));
    const glm::uvec2 pixel(glm::clamp(place * size, glm::vec2(0.0F), size - 1.0F));
    const std::size_t index = (static_cast<std::size_t>(pixel.y) * image.width()) + pixel.x;
    return static_cast<float>(image.data()[(index * 4) + 3]) / FULL;
}

/**
 * Whether a point is inside a polygon, which counts the edges to one side of it.
 **/
bool inside(const std::vector<glm::vec2>& polygon, const glm::vec2& point) {
    bool odd = false;
    for (std::size_t index = 0; index < polygon.size(); index++) {
        const glm::vec2& from = polygon[index];
        const glm::vec2& to = polygon[(index + 1) % polygon.size()];
        if ((from.y > point.y) != (to.y > point.y) && point.x < from.x + ((to.x - from.x) * (point.y - from.y) / (to.y - from.y))) {
            odd = !odd;
        }
    }
    return odd;
}

};  // namespace

/**
 **/
std::span<const std::uint16_t> triangles(const Part& part) {
    if (part.kind == Part::Kind::Region && part.positions.size() == 4) {
        return REGION;
    }
    return part.kind == Part::Kind::Mesh ? std::span<const std::uint16_t>(part.indices) : std::span<const std::uint16_t>();
}

/**
 **/
std::optional<std::size_t> partAt(const Posed& posed, const glm::vec2& point, Images* images) {
    std::optional<std::size_t> front;
    bool shows = true;
    for (std::size_t index = 0; index < posed.parts.size(); index++) {
        const Part& part = posed.parts[index];
        if (part.kind == Part::Kind::ClipStart) {
            shows = inside(part.positions, point) != part.outside;
            continue;
        }
        if (part.kind == Part::Kind::ClipEnd) {
            shows = true;
            continue;
        }
        const std::optional<glm::vec2> place = shows ? imagePoint(part, point) : std::nullopt;
        if (!place) {
            continue;
        }
        const Images::Held& image = images->of(posed.rig->rig.images[part.image].texture);
        if ((image.pixels ? alphaAt(*image.pixels, *place) : 1.0F) * part.colour.a >= CLEAR) {
            front = index;
        }
    }
    return front;
}

};  // namespace v3d::editor::view::figure
