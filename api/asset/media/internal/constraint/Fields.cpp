/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fields.h"

#include <api/asset/media/internal/RigFields.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>

#include "Joints.h"

namespace v3d::asset::media::internal::constraint {

Fields::Fields(const boost::json::object& object, const Joints& joints, const std::string& what) :
    object_(object),
    joints_(joints),
    what_(what) {
}

bool Fields::has(std::string_view key) const {
    return object_.contains(key);
}

void Fields::refuse(const v3d::type::Failure& failure) {
    if (!failure_) {
        failure_ = failure;
    }
}

void Fields::refuse(const std::string& reason) {
    refuse(v3d::type::Failure{ .reason = what_ + reason, .place = {} });
}

std::expected<void, v3d::type::Failure> Fields::checked() const {
    if (failure_) {
        return std::unexpected(*failure_);
    }
    return {};
}

float Fields::finite(std::string_view key, float value) {
    if (!std::isfinite(value)) {
        refuse("'s " + std::string(key) + " is out of range");
        return 0.0F;
    }
    return value;
}

std::optional<float> Fields::numberIf(std::string_view key) {
    const Read<std::optional<float>> read = floatAt(object_, key, what_);
    if (!read) {
        refuse(read.error());
        return std::nullopt;
    }
    return *read;
}

float Fields::number(std::string_view key, float fallback) {
    return numberIf(key).value_or(fallback);
}

bool Fields::flag(std::string_view key, bool fallback) {
    const Read<bool> read = boolOr(object_, key, fallback, what_);
    if (!read) {
        refuse(read.error());
    }
    return read.value_or(fallback);
}

std::string Fields::word(std::string_view key) {
    const Read<std::optional<std::string>> read = text(object_, key, what_);
    if (!read) {
        refuse(read.error());
        return {};
    }
    return read->value_or(std::string());
}

std::size_t Fields::index(std::string_view key, std::size_t count, std::string_view held) {
    const Read<std::int64_t> read = integerOr(object_, key, -1, what_);
    if (!read) {
        refuse(read.error());
        return 0;
    }
    if (*read < 0 || static_cast<std::uint64_t>(*read) >= count) {
        refuse("'s " + std::string(key) + " is not the index of " + std::string(held));
        return 0;
    }
    return static_cast<std::size_t>(*read);
}

std::uint16_t Fields::jointOf(std::string_view key, const boost::json::value& value) {
    const std::optional<std::uint16_t> joint = value.is_int64() ? joints_.at(value.as_int64()) : std::nullopt;
    if (!joint) {
        refuse("'s " + std::string(key) + " names a node that is not a joint");
    }
    return joint.value_or(0);
}

std::optional<std::uint16_t> Fields::jointIf(std::string_view key) {
    const boost::json::value* value = object_.if_contains(key);
    return value != nullptr ? std::optional<std::uint16_t>(jointOf(key, *value)) : std::nullopt;
}

std::uint16_t Fields::joint(std::string_view key) {
    const std::optional<std::uint16_t> found = jointIf(key);
    if (!found) {
        refuse(" has no " + std::string(key));
    }
    return found.value_or(0);
}

std::vector<std::uint16_t> Fields::joints(std::string_view key) {
    std::vector<std::uint16_t> found;
    const boost::json::value* value = object_.if_contains(key);
    const boost::json::array* listed = value != nullptr ? value->if_array() : nullptr;
    if (listed == nullptr || listed->empty()) {
        refuse(" has no list of " + std::string(key));
        return found;
    }
    for (const boost::json::value& item : *listed) {
        const std::uint16_t joint = jointOf(key, item);
        if (std::ranges::find(found, joint) != found.end()) {
            refuse("'s " + std::string(key) + " names a joint twice");
        }
        found.push_back(joint);
    }
    return found;
}

void Fields::apart(std::string_view key, std::uint16_t joint, const std::vector<std::uint16_t>& posed) {
    const auto moves = [this, joint](std::uint16_t above) { return joints_.follows(joint, above); };
    if (std::ranges::any_of(posed, moves)) {
        refuse("'s " + std::string(key) + " moves with a joint it poses");
    }
}

};  // namespace v3d::asset::media::internal::constraint
