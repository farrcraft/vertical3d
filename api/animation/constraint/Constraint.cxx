/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Constraint.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "Values.h"

namespace v3d::animation::constraint {

Values Constraint::rest() const {
    return { .joint = writes.empty() ? std::uint16_t{ 0 } : writes.front(), .numbers = numbers, .switches = switches };
}

bool Constraint::within(std::size_t joints) const {
    const auto known = [joints](std::uint16_t joint) { return joint < joints; };
    return std::ranges::all_of(reads, known) && std::ranges::all_of(writes, known);
}

};  // namespace v3d::animation::constraint
