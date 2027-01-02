/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Numbers.h"

#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <map>

#include "Constraint.h"
#include "Kind.h"
#include "List.h"

namespace v3d::editor::scene::constraint {

/**
 **/
std::map<std::int64_t, item::Item::Numbers> numbersOf(const List& list) {
    std::map<std::int64_t, item::Item::Numbers> numbers;
    for (const Constraint& each : list.constraints()) {
        for (const Kind::Setting& setting : each.kind->settings()) {
            numbers[each.items.front()][List::path(each.id, setting.name)] =
                { .value = each.numbers.at(setting.name), .minimum = setting.minimum, .maximum = setting.maximum };
        }
    }
    return numbers;
}

};  // namespace v3d::editor::scene::constraint
