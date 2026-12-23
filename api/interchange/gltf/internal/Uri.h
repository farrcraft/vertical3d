/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <string_view>

namespace v3d::interchange::gltf::internal {

/**
 * A file name as a relative URI, with every byte but the letters, the digits and "-._~"
 * written as a percent and two hex digits.
 **/
std::string uriOf(std::string_view name);

};  // namespace v3d::interchange::gltf::internal
