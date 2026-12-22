/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "EventFields.h"

#include <api/animation/Event.h>
#include <api/asset/media/internal/GltfData.h>
#include <api/asset/media/internal/RigFields.h>
#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>

namespace v3d::asset::media::internal {

namespace {

using v3d::animation::Event;

/**
 * A number a float can hold, or nothing when the key is absent.
 **/
Read<std::optional<float>> floatAt(const boost::json::object& object, std::string_view key, const std::string& what) {
    if (!object.contains(key)) {
        return std::nullopt;
    }
    const Read<double> value = numberOr(object, key, 0.0, what);
    if (!value) {
        return std::unexpected(value.error());
    }
    if (std::abs(*value) > static_cast<double>(std::numeric_limits<float>::max())) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is out of range");
    }
    return static_cast<float>(*value);
}

/**
 * A whole number of a type, or nothing when the key is absent.
 **/
template <typename T>
Read<std::optional<T>> wholeAt(const boost::json::object& object, std::string_view key, const std::string& what) {
    if (!object.contains(key)) {
        return std::nullopt;
    }
    const Read<std::int64_t> value = integerOr(object, key, 0, what);
    if (!value) {
        return std::unexpected(value.error());
    }
    if (*value < std::int64_t{ std::numeric_limits<T>::min() } || *value > std::int64_t{ std::numeric_limits<T>::max() }) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is out of range");
    }
    return static_cast<T>(*value);
}

/**
 * The integer, number and text an event or a key gives, and its sound's volume and balance, as a
 * key that has no time and names no event yet.
 **/
Read<Event::Key> valuesOf(const boost::json::object& object, const std::string& what) {
    const Read<std::optional<std::int32_t>> integer = wholeAt<std::int32_t>(object, "integer", what);
    const Read<std::optional<float>> number = floatAt(object, "number", what);
    const Read<std::optional<std::string>> words = text(object, "text", what);
    const Read<std::optional<float>> volume = floatAt(object, "volume", what);
    const Read<std::optional<float>> balance = floatAt(object, "balance", what);
    if (const std::optional<v3d::type::Failure> failure = failed(integer, number, words, volume, balance)) {
        return std::unexpected(*failure);
    }
    return Event::Key{ .integer = *integer, .number = *number, .text = *words, .volume = *volume, .balance = *balance };
}

Read<Event> eventOf(const boost::json::object& object, const std::string& what) {
    const Read<std::optional<std::string>> name = text(object, "name", what);
    const Read<std::optional<std::string>> sound = text(object, "sound", what);
    const Read<Event::Key> given = valuesOf(object, what);
    if (const std::optional<v3d::type::Failure> failure = failed(name, sound, given)) {
        return std::unexpected(*failure);
    }
    Event event;
    event.name = name->value_or(std::string());
    event.sound = sound->value_or(std::string());
    // each value it gives, over what an event holds without one
    event.defaults = event.at(*given);
    return event;
}

Read<Event::Key> keyOf(const boost::json::object& object, const std::string& what) {
    const Read<std::optional<float>> time = floatAt(object, "time", what);
    const Read<std::optional<std::uint32_t>> event = wholeAt<std::uint32_t>(object, "event", what);
    Read<Event::Key> key = valuesOf(object, what);
    if (const std::optional<v3d::type::Failure> failure = failed(time, event, key)) {
        return std::unexpected(*failure);
    }
    if (!*time) {
        return v3d::type::fail(what + " has no time");
    }
    if (!*event) {
        return v3d::type::fail(what + " names no event");
    }
    key->time = **time;
    key->event = **event;
    return key;
}

/**
 * Each object of an array, read by a function, or an empty list when the array is absent.
 *
 * @param what names one of the array's items, before its index
 **/
template <typename T>
Read<std::vector<T>> listOf(const boost::json::object& holder, std::string_view key, const std::string& what,
    Read<T> (*read)(const boost::json::object& object, const std::string& what)) {
    std::vector<T> found;
    const boost::json::value* listed = holder.if_contains(key);
    if (listed == nullptr) {
        return found;
    }
    const boost::json::array* array = listed->if_array();
    if (array == nullptr) {
        return v3d::type::fail("its " + std::string(key) + " are not an array");
    }
    found.reserve(array->size());
    for (const boost::json::value& item : *array) {
        const std::string named = what + " at index " + std::to_string(found.size());
        const boost::json::object* object = item.if_object();
        if (object == nullptr) {
            return v3d::type::fail(named + " is not an object");
        }
        Read<T> value = read(*object, named);
        if (!value) {
            return std::unexpected(value.error());
        }
        found.push_back(std::move(*value));
    }
    return found;
}

Read<std::vector<Event::Key>> keysOf(const boost::json::object& holder) {
    return listOf<Event::Key>(holder, "events", "the event key", &keyOf);
}

Read<std::vector<Event::Key>> rigKeysOf(const boost::json::object& rig, const std::string& what) {
    Read<std::vector<Event::Key>> keys = keysOf(rig);
    if (!keys) {
        return v3d::type::fail(what + ": " + keys.error().reason);
    }
    return keys;
}

};  // namespace

Read<std::vector<Event>> readEvents(const boost::json::object& holder) {
    Read<std::vector<Event>> events = listOf<Event>(holder, "events", "the event", &eventOf);
    if (!events) {
        return events;
    }
    if (const Read<void> valid = Event::validate(*events); !valid) {
        return std::unexpected(valid.error());
    }
    return events;
}

Read<EventKeys> readEventKeys(const cgltf_animation& animation) {
    const Read<std::optional<boost::json::object>> fields = extension(animation.extensions, animation.extensions_count, "V3D_rig");
    if (!fields) {
        return std::unexpected(fields.error());
    }
    if (!*fields) {
        return EventKeys{};
    }
    Read<std::vector<Event::Key>> model = keysOf(**fields);
    if (!model) {
        return std::unexpected(model.error());
    }
    Read<std::vector<std::vector<Event::Key>>> rigs = listOf<std::vector<Event::Key>>(**fields, "rigs", "the rig", &rigKeysOf);
    if (!rigs) {
        return std::unexpected(rigs.error());
    }
    return EventKeys{ .model = std::move(*model), .rigs = std::move(*rigs) };
}

};  // namespace v3d::asset::media::internal
