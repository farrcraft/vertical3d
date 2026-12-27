/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Slot.h>

#include <algorithm>
#include <functional>
#include <map>
#include <string>

namespace v3d::interchange::rig::internal {

/**
 * How V3D_rig names a value, the reverse of reading one of several words.
 *
 * @param names every value, by its name
 * @param value the value to name
 * @return its name, or an empty string when it has none
 **/
template <typename T>
std::string nameOf(const std::map<std::string, T, std::less<>>& names, T value) {
    const auto found = std::ranges::find_if(names, [value](const auto& each) { return each.second == value; });
    return found != names.end() ? found->first : std::string();
}

/**
 * How a slot's parts are blended, by name.
 **/
const std::map<std::string, v3d::animation::rig::Slot::Blend, std::less<>>& blends();

};  // namespace v3d::interchange::rig::internal
