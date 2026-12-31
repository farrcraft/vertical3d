/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Images.h"
#include "Posed.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::figure {

/**
 * How much of a part has to be there for a click to hit it, from 0 to 1. Below it the part is
 * clear, and the click passes to what is behind.
 **/
constexpr float CLEAR = 0.05F;

/**
 * How much of each corner of a triangle a point is made of, or nothing for a point outside it.
 **/
std::optional<glm::vec3> within(const std::array<glm::vec2, 3>& corners, const glm::vec2& point);

/**
 * The corners of a part's triangles, three for each, as indices into its positions.
 **/
std::span<const std::uint16_t> triangles(const v3d::animation::rig::Part& part);

/**
 * The part of a figure in front at a point of its plane, by its draw order.
 *
 * A part is hit where its image is not clear, by the alpha the image, the slot and the attachment
 * give together. One whose image cannot be read is hit all over, as it is drawn. A part is hit
 * only where the clip open over it lets it show.
 *
 * @param point in the figure's space
 * @return the part's place in the figure's list, or nothing when every part there is clear
 **/
std::optional<std::size_t> partAt(const Posed& posed, const glm::vec2& point, Images* images);

};  // namespace v3d::editor::view::figure
