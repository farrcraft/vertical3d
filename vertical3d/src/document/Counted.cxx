/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Counted.h"

#include <cstddef>
#include <string>
#include <string_view>

namespace v3d::editor::document {

std::string counted(std::size_t number, std::string_view one, std::string_view many) {
    return std::to_string(number) + " " + std::string(number == 1 ? one : many);
}

};  // namespace v3d::editor::document
