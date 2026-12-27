/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/brep/weight/Spread.h>

#include <string>
#include <vector>

namespace v3d::editor::command::skin {

/**
 * Which weights of a skinned mesh its joints give, and how.
 **/
struct Weighing final {
    std::vector<v3d::brep::Index> points;
    std::vector<std::string> groups{};      /**< the skin's groups to weigh, or empty for each that is not locked **/
    std::vector<std::string> locked{};      /**< the groups whose weights stay as they are **/
    v3d::brep::weight::Spread spread{};
};

};  // namespace v3d::editor::command::skin
