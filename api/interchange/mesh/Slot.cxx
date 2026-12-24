/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slot.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::interchange::mesh {

std::size_t addSlot(std::vector<Slot>* slots, std::string_view name, std::optional<std::size_t> material) {
    const std::string base(name.empty() ? std::string_view("material") : name);
    std::string free = base;
    for (int count = 1; std::ranges::contains(*slots, free, &Slot::name); count++) {
        free = base + "_" + std::to_string(count);
    }
    slots->push_back({ .name = free, .material = material });
    return slots->size() - 1;
}

};  // namespace v3d::interchange::mesh
