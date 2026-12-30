/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Keying.h"

#include <api/animation/constraint/Keys.h>
#include <api/interchange/rig/Extension.h>
#include <api/interchange/rig/Fields.h>
#include <api/interchange/rig/internal/Sampled.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>

#include "Kind.h"

namespace v3d::interchange::rig::constraint {

namespace {

using v3d::animation::constraint::Keys;

Read<Keys::Reset> resetOf(const boost::json::object& object, const std::string& what) {
    const Read<std::optional<float>> time = floatAt(object, "time", what);
    const Read<std::int64_t> constraint = integerOr(object, "constraint", 0, what);
    if (const std::optional<v3d::type::Failure> failure = failed(time, constraint)) {
        return std::unexpected(*failure);
    }
    if (!*time) {
        return v3d::type::fail(what + " has no time");
    }
    Keys::Reset reset{ .time = **time };
    if (object.contains("constraint")) {
        if (*constraint < 0 || *constraint > std::int64_t{ std::numeric_limits<std::uint16_t>::max() }) {
            return v3d::type::fail(what + " is for a constraint there is not");
        }
        reset.constraint = static_cast<std::uint16_t>(*constraint);
    }
    return reset;
}

Read<std::vector<Keys::Reset>> resetsOf(const boost::json::object& holder) {
    return listOf<Keys::Reset>(holder, "resets", "the reset", &resetOf);
}

Read<std::vector<Keys::Reset>> rigResetsOf(const boost::json::object& rig, const std::string& what) {
    Read<std::vector<Keys::Reset>> resets = resetsOf(rig);
    if (!resets) {
        return v3d::type::fail(what + ": " + resets.error().reason);
    }
    return resets;
}

};  // namespace

Keying::Keying(std::span<const Kind> kinds) :
    kinds_(kinds) {
}

std::expected<float, v3d::type::Failure> Keying::read(const cgltf_animation_sampler& sampler, const std::string& pointer, Keys* keys) const {
    const std::vector<std::string> parts = pointerParts(pointer);
    if (parts.size() < 2) {
        return v3d::type::fail("the keys of " + pointer + " key nothing V3D_rig holds");
    }
    const std::string& field = parts.back();
    const std::optional<std::size_t> index = pointerIndex(parts[parts.size() - 2]);
    if (!index || *index >= kinds_.size()) {
        return v3d::type::fail("the keys of " + pointer + " key a constraint the file does not hold");
    }
    const Kind& kind = kinds_[*index];
    const std::optional<Kind::Value> value = kind.find(field);
    if (!value) {
        return v3d::type::fail("the keys of " + pointer + " key nothing a constraint of the type " + std::string(kind.type) + " can have keyed");
    }
    const auto keyed = static_cast<std::uint16_t>(*index);
    if (value->width == 0) {
        const Read<internal::Sampled> found = internal::Sampled::readSteps(sampler, pointer);
        if (!found) {
            return std::unexpected(found.error());
        }
        Keys::Switch track{ .constraint = keyed, .index = static_cast<std::uint16_t>(value->index), .times = found->times, .values = {} };
        for (const float held : found->values) {
            track.values.push_back(held != 0.0F);
        }
        keys->switches.push_back(std::move(track));
        return found->times.back();
    }
    const Read<internal::Sampled> found = internal::Sampled::read(sampler, value->width, pointer);
    if (!found) {
        return std::unexpected(found.error());
    }
    for (std::size_t part = 0; part < value->width; part++) {
        Keys::Number track{ .constraint = keyed, .index = static_cast<std::uint16_t>(value->index + part), .interpolation = found->interpolation,
            .times = found->times, .values = {} };
        track.values.reserve(found->values.size() / value->width);
        for (std::size_t at = part; at < found->values.size(); at += value->width) {
            track.values.push_back(found->values[at]);
        }
        keys->numbers.push_back(std::move(track));
    }
    return found->times.back();
}

std::expected<Keying::Resets, v3d::type::Failure> Keying::resets(const cgltf_animation& animation) {
    const Read<std::optional<boost::json::object>> fields = extension(animation.extensions, animation.extensions_count, "V3D_rig");
    if (!fields) {
        return std::unexpected(fields.error());
    }
    if (!*fields) {
        return Resets{};
    }
    Read<std::vector<Keys::Reset>> model = resetsOf(**fields);
    if (!model) {
        return std::unexpected(model.error());
    }
    Read<std::vector<std::vector<Keys::Reset>>> rigs = listOf<std::vector<Keys::Reset>>(**fields, "rigs", "the rig", &rigResetsOf);
    if (!rigs) {
        return std::unexpected(rigs.error());
    }
    return Resets{ .model = std::move(*model), .rigs = std::move(*rigs) };
}

std::expected<void, v3d::type::Failure> Keying::check(std::span<const Keys::Reset> resets) const {
    float before = 0.0F;
    for (std::size_t index = 0; index < resets.size(); index++) {
        const Keys::Reset& reset = resets[index];
        const std::string what = "the reset at index " + std::to_string(index);
        if (reset.time < 0.0F) {
            return v3d::type::fail(what + " has a time that is negative");
        }
        if (reset.time < before) {
            return v3d::type::fail(what + " comes before the one before it");
        }
        if (reset.constraint && (*reset.constraint >= kinds_.size() || !kinds_[*reset.constraint].springs)) {
            return v3d::type::fail(what + " is for a constraint that is not of the type physics");
        }
        before = reset.time;
    }
    return {};
}

};  // namespace v3d::interchange::rig::constraint
