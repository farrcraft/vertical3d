/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Keys.h"

#include <api/animation/constraint/Keys.h>

#include <algorithm>

namespace v3d::interchange::constraint {

bool same(const v3d::animation::constraint::Keys& one, const v3d::animation::constraint::Keys& other) {
    using v3d::animation::constraint::Keys;
    const auto numbers = [](const Keys::Number& left, const Keys::Number& right) {
        return left.constraint == right.constraint && left.index == right.index && left.interpolation == right.interpolation && left.times == right.times &&
            left.values == right.values;
    };
    const auto switches = [](const Keys::Switch& left, const Keys::Switch& right) {
        return left.constraint == right.constraint && left.index == right.index && left.times == right.times && left.values == right.values;
    };
    const auto resets = [](const Keys::Reset& left, const Keys::Reset& right) { return left.constraint == right.constraint && left.time == right.time; };
    return std::ranges::equal(one.numbers, other.numbers, numbers) && std::ranges::equal(one.switches, other.switches, switches) &&
        std::ranges::equal(one.resets, other.resets, resets);
}

};  // namespace v3d::interchange::constraint
