/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Members.h"

#include <api/asset/Json.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <cmath>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <boost/json/array.hpp>
#include <boost/json/object.hpp>
#include <boost/json/value.hpp>

namespace v3d::ui::loader {

std::optional<std::string> optionalString(const v3d::log::Logger& logger, const boost::json::object& entry,
    std::string_view key) {
    if (!entry.contains(key)) {
        return std::nullopt;
    }
    std::optional<std::string> value = v3d::asset::readString(entry, key);
    if (!value) {
        logger.get()->warn("The ui member [{}] is not a string, so it is ignored", key);
    }
    return value;
}

std::optional<float> optionalNumber(const v3d::log::Logger& logger, const boost::json::object& entry,
    std::string_view key) {
    if (!entry.contains(key)) {
        return std::nullopt;
    }
    const std::optional<double> value = v3d::asset::readNumber(entry, key);
    if (!value || std::abs(*value) > static_cast<double>(std::numeric_limits<float>::max())) {
        logger.get()->warn("The ui member [{}] is not a number, so it is ignored", key);
        return std::nullopt;
    }
    return static_cast<float>(*value);
}

std::optional<int> optionalInt(const v3d::log::Logger& logger, const boost::json::object& entry,
    std::string_view key, int minimum) {
    if (!entry.contains(key)) {
        return std::nullopt;
    }
    const std::optional<int> value = v3d::asset::readInt(entry, key);
    if (!value || *value < minimum) {
        logger.get()->warn("The ui member [{}] is not a whole number from {} up, so it is ignored", key, minimum);
        return std::nullopt;
    }
    return value;
}

bool optionalFlag(const v3d::log::Logger& logger, const boost::json::object& entry, std::string_view key,
    bool fallback) {
    if (!entry.contains(key)) {
        return fallback;
    }
    const std::optional<bool> value = v3d::asset::readBool(entry, key);
    if (!value) {
        logger.get()->warn("The ui member [{}] is not true or false, so it is ignored", key);
        return fallback;
    }
    return *value;
}

const boost::json::array* optionalArray(const v3d::log::Logger& logger, const boost::json::object& entry,
    std::string_view key) {
    if (!entry.contains(key)) {
        return nullptr;
    }
    const boost::json::array* value = v3d::asset::readArray(entry, key);
    if (value == nullptr) {
        logger.get()->warn("The ui member [{}] is not an array, so it is ignored", key);
    }
    return value;
}

std::expected<std::string, v3d::type::Failure> requiredString(const boost::json::object& entry, std::string_view key,
    std::string_view what) {
    std::optional<std::string> value = v3d::asset::readString(entry, key);
    if (!value) {
        return v3d::type::fail(std::string(what) + " needs a string \"" + std::string(key) + "\"");
    }
    return std::move(*value);
}

std::expected<const boost::json::array*, v3d::type::Failure> requiredArray(const boost::json::object& entry,
    std::string_view key, std::string_view what) {
    const boost::json::array* value = v3d::asset::readArray(entry, key);
    if (value == nullptr) {
        return v3d::type::fail(std::string(what) + " needs an array \"" + std::string(key) + "\"");
    }
    return value;
}

std::expected<const boost::json::object*, v3d::type::Failure> requiredObject(const boost::json::value& entry,
    std::string_view what) {
    if (!entry.is_object()) {
        return v3d::type::fail(std::string(what) + " has an entry that is not an object");
    }
    return &entry.as_object();
}

std::unexpected<v3d::type::Failure> within(std::string_view part, const v3d::type::Failure& failure) {
    return std::unexpected(v3d::type::Failure{ .reason = std::string(part) + ": " + failure.reason, .place = failure.place });
}

void unknownWord(const v3d::log::Logger& logger, std::string_view key, std::string_view word) {
    logger.get()->warn("The ui member [{}] has no value [{}], so it is ignored", key, word);
}

};  // namespace v3d::ui::loader
