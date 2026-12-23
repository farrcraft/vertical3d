/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::interchange::usd::test {

/**
 * Check a written stage with OpenUSD's geometry, light, shading and utility validators, which find
 * no error or warning in it. A shader's id and its inputs are held to the definitions of
 * UsdPreviewSurface's nodes and of MaterialX's.
 **/
void validate(const std::string& path);

};  // namespace v3d::interchange::usd::test
