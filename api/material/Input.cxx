/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Input.h"

#include <string_view>

namespace v3d::material {

bool isNormal(std::string_view input) {
    return input == "normal" || input.ends_with("_normal");
}

};  // namespace v3d::material
