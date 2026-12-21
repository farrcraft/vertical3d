/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Event.h"

#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <expected>
#include <set>
#include <span>
#include <string>
#include <string_view>

namespace v3d::animation {

Event::Values Event::at(const Key& key) const {
    return {
        .integer = key.integer.value_or(defaults.integer),
        .number = key.number.value_or(defaults.number),
        .text = key.text.value_or(defaults.text),
        .volume = key.volume.value_or(defaults.volume),
        .balance = key.balance.value_or(defaults.balance)
    };
}

std::expected<void, v3d::type::Failure> Event::validate(std::span<const Event> events) {
    std::set<std::string_view> names;
    for (std::size_t index = 0; index < events.size(); index++) {
        const Event& event = events[index];
        if (event.name.empty()) {
            return v3d::type::fail("the event at index " + std::to_string(index) + " has no name");
        }
        if (!names.insert(event.name).second) {
            return v3d::type::fail("two events are named \"" + event.name + "\"");
        }
        if (!std::isfinite(event.defaults.number) || !std::isfinite(event.defaults.volume) || !std::isfinite(event.defaults.balance)) {
            return v3d::type::fail("the event \"" + event.name + "\" has a value that is not finite");
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> Event::validate(std::span<const Key> keys, std::span<const Event> events) {
    for (std::size_t index = 0; index < keys.size(); index++) {
        const Key& key = keys[index];
        const std::string named = "the event key at index " + std::to_string(index);
        if (key.event >= events.size()) {
            return v3d::type::fail(named + " names no event");
        }
        if (!std::isfinite(key.time) || key.time < 0.0F) {
            return v3d::type::fail(named + " has a time that is negative or not finite");
        }
        if (index > 0 && key.time < keys[index - 1].time) {
            return v3d::type::fail(named + " comes before the one before it");
        }
        if (!std::isfinite(key.number.value_or(0.0F)) || !std::isfinite(key.volume.value_or(0.0F)) || !std::isfinite(key.balance.value_or(0.0F))) {
            return v3d::type::fail(named + " has a value that is not finite");
        }
    }
    return {};
}

};  // namespace v3d::animation
