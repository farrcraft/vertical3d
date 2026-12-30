/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::control::deform {

/**
 * Draw a list of names.
 *
 * @param chosen the index of the name shown, or one past the names for none
 * @return the index of another name, on the frame it is chosen
 **/
std::optional<std::size_t> pick(v3d::ui::Immediate* ui, const std::string& label, const std::vector<std::string>& names, std::size_t chosen);

};  // namespace v3d::editor::control::deform
