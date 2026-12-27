/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Events.h"

#include <api/animation/Event.h>
#include <api/interchange/rig/Extension.h>
#include <api/interchange/rig/Fields.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::rig {

namespace {

using v3d::animation::Event;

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

/**
 * Give an object the values a key holds, which valuesOf() reads.
 **/
void write(const Event::Key& values, boost::json::object* object) {
    if (values.integer) {
        (*object)["integer"] = *values.integer;
    }
    if (values.number) {
        (*object)["number"] = *values.number;
    }
    if (values.text) {
        (*object)["text"] = *values.text;
    }
    if (values.volume) {
        (*object)["volume"] = *values.volume;
    }
    if (values.balance) {
        (*object)["balance"] = *values.balance;
    }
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

void writeEvents(const std::vector<Event>& events, boost::json::object* holder) {
    boost::json::array written;
    for (const Event& event : events) {
        const Event::Values usual;
        const Event::Values& own = event.defaults;
        boost::json::object made{ { "name", event.name } };
        if (!event.sound.empty()) {
            made["sound"] = event.sound;
        }
        // a value an event holds without one is left out
        write({ .integer = own.integer != usual.integer ? std::optional(own.integer) : std::nullopt,
            .number = own.number != usual.number ? std::optional(own.number) : std::nullopt,
            .text = own.text != usual.text ? std::optional(own.text) : std::nullopt,
            .volume = own.volume != usual.volume ? std::optional(own.volume) : std::nullopt,
            .balance = own.balance != usual.balance ? std::optional(own.balance) : std::nullopt }, &made);
        written.push_back(std::move(made));
    }
    if (!written.empty()) {
        (*holder)["events"] = std::move(written);
    }
}

void writeEventKeys(const std::vector<Event::Key>& keys, boost::json::object* holder) {
    boost::json::array written;
    for (const Event::Key& key : keys) {
        boost::json::object made{ { "time", key.time }, { "event", key.event } };
        write(key, &made);
        written.push_back(std::move(made));
    }
    if (!written.empty()) {
        (*holder)["events"] = std::move(written);
    }
}

};  // namespace v3d::interchange::rig
