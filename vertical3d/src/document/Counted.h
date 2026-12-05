/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace v3d::editor::document {

/**
 * @param one what one of them is called
 * @param many what more than one, or none, are called
 * @return a count as the editor writes it, the word singular for one: "1 item", "3 items",
 *         "0 vertices"
 **/
std::string counted(std::size_t number, std::string_view one, std::string_view many);

};  // namespace v3d::editor::document
