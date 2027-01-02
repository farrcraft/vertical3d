/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rules.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <set>
#include <string>

#include "Constraint.h"
#include "Kind.h"
#include "List.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
Rules::Rules(const std::function<boost::shared_ptr<item::Item>(std::int64_t)>& item, const std::function<auto(std::int64_t) -> std::int64_t>& parent) :
    item_(item),
    parent_(parent) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Rules::check(const List& list) const {
    std::set<std::int64_t> ids;
    std::set<std::string> names;
    for (const Constraint& constraint : list.constraints()) {
        if (constraint.name.empty()) {
            return v3d::type::fail("a constraint has no name");
        }
        if (!names.insert(constraint.name).second || !ids.insert(constraint.id).second) {
            return v3d::type::fail("another constraint has the name or the id of " + constraint.name);
        }
        if (auto checked = check(constraint); !checked) {
            return checked;
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Rules::check(const Constraint& constraint) const {
    return numbers(constraint)
        .and_then([&]() { return posed(constraint); })
        .and_then([&]() { return chained(constraint); })
        .and_then([&]() { return followed(constraint, constraint.target); })
        .and_then([&]() -> std::expected<void, v3d::type::Failure> {
            if (constraint.pole != 0 && !constraint.kind->poled()) {
                return v3d::type::fail(constraint.name + " cannot have " + called(constraint.pole) + " as a pole, since its kind has none");
            }
            return followed(constraint, constraint.pole);
        });
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which item, then what it may be beneath
bool Rules::beneath(std::int64_t item, std::int64_t above) const {
    std::int64_t at = parent_(item);
    while (at != 0 && at != above) {
        at = parent_(at);
    }
    return at != 0;
}

/**
 **/
std::string Rules::called(std::int64_t item) const {
    const boost::shared_ptr<item::Item> found = item_(item);
    return found ? found->name() : "item " + std::to_string(item);
}

/**
 **/
std::expected<void, v3d::type::Failure> Rules::numbers(const Constraint& constraint) {
    if (!constraint.kind || constraint.id <= 0) {
        return v3d::type::fail(constraint.name + " has no kind or no id");
    }
    for (const Kind::Setting& setting : constraint.kind->settings()) {
        const auto held = constraint.numbers.find(setting.name);
        const bool within = held != constraint.numbers.end() && std::isfinite(held->second) && held->second >= setting.minimum && held->second <= setting.maximum;
        if (!within) {
            return v3d::type::fail("the " + setting.name + " of " + constraint.name + " is missing or out of range");
        }
    }
    if (constraint.numbers.size() != constraint.kind->settings().size()) {
        return v3d::type::fail(constraint.name + " has a number its kind does not");
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Rules::posed(const Constraint& constraint) const {
    if (constraint.items.empty()) {
        return v3d::type::fail(constraint.name + " poses no item");
    }
    if (constraint.kind->single() && constraint.items.size() > 1) {
        return v3d::type::fail(constraint.name + " poses one item, and was given " + called(constraint.items[0]) + " and " + called(constraint.items[1]));
    }
    std::set<std::int64_t> met;
    for (const std::int64_t each : constraint.items) {
        const boost::shared_ptr<item::Item> found = item_(each);
        if (!found) {
            return v3d::type::fail(constraint.name + " poses " + called(each) + ", which is not in the scene");
        }
        if (!met.insert(each).second) {
            return v3d::type::fail(constraint.name + " poses " + found->name() + " twice");
        }
        if (found->kind() == item::Item::Kind::Joint2D) {
            return v3d::type::fail(constraint.name + " cannot pose " + found->name() + ", which is a 2D joint");
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Rules::chained(const Constraint& constraint) const {
    if (!constraint.kind->chains()) {
        return {};
    }
    for (std::size_t place = 0; place < constraint.items.size(); place++) {
        const std::int64_t each = constraint.items[place];
        if (item_(each)->kind() != item::Item::Kind::Joint) {
            return v3d::type::fail(constraint.name + " bends a chain of joints, and " + called(each) + " is not a joint");
        }
        if (place > 0 && !beneath(each, constraint.items[place - 1])) {
            return v3d::type::fail(constraint.name + " bends a chain, in which " + called(each) + " has to be beneath " + called(constraint.items[place - 1]));
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Rules::followed(const Constraint& constraint, std::int64_t read) const {
    const boost::shared_ptr<item::Item> found = read == 0 ? nullptr : item_(read);
    if (!found) {
        return {};
    }
    if (found->kind() == item::Item::Kind::Joint2D) {
        return v3d::type::fail(constraint.name + " cannot follow " + found->name() + ", which is a 2D joint");
    }
    if (std::ranges::find(constraint.items, read) != constraint.items.end()) {
        return v3d::type::fail(constraint.name + " cannot follow " + found->name() + ", which it poses");
    }
    const auto above = std::ranges::find_if(constraint.items, [&](std::int64_t each) { return beneath(read, each); });
    if (above != constraint.items.end()) {
        return v3d::type::fail(constraint.name + " cannot follow " + found->name() + ", which is beneath " + called(*above) + ", an item it poses");
    }
    return {};
}

};  // namespace v3d::editor::scene::constraint
