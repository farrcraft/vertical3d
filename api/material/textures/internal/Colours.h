/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/colour/Config.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

namespace v3d::material::textures::internal {

/** The space colours are in, and the one they are converted into. **/
struct Spaces {
    std::string from {};
    std::string to {};
};

/**
 * Convert colours from one space to another, unless either is data.
 *
 * @param values three floats a colour
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> convertColours(const v3d::colour::Config& colours, const Spaces& spaces, std::vector<float>* values);

};  // namespace v3d::material::textures::internal
