/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Payload.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store {

namespace {

/**
 * @return how many numbers a field of a kind holds: one more than the last element stored in it
 **/
std::size_t width(scene::item::Item::Kind kind, std::string_view field) {
    std::size_t count = 0;
    for (const scene::Pose::Property& property : scene::added(kind)) {
        if (property.field == field) {
            count = std::max(count, property.element + 1);
        }
    }
    return count;
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> exactly(const boost::json::object& payload, std::initializer_list<const char*> keys) {
    for (const char* key : keys) {
        if (!payload.contains(key)) {
            return v3d::type::fail(std::string("its payload has no ") + key);
        }
    }
    if (payload.size() != keys.size()) {
        return v3d::type::fail("its payload has a field its version does not define");
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> exactly(const boost::json::object& payload, const std::vector<std::string>& keys) {
    for (const std::string& key : keys) {
        if (!payload.contains(key)) {
            return v3d::type::fail("its payload has no " + key);
        }
    }
    if (payload.size() != keys.size()) {
        return v3d::type::fail("its payload has a field its version does not define");
    }
    return {};
}

/**
 **/
bool numbers(const boost::json::value& value, std::size_t count, float* out) {
    if (count == 1) {
        if (!value.is_number()) {
            return false;
        }
        out[0] = static_cast<float>(value.to_number<double>());
        return std::isfinite(out[0]);
    }
    if (!value.is_array() || value.as_array().size() != count) {
        return false;
    }
    for (std::size_t index = 0; index < count; index++) {
        if (!numbers(value.as_array()[index], 1, &out[index])) {
            return false;
        }
    }
    return true;
}

/**
 **/
std::string_view word(const boost::json::value& value) {
    return value.is_string() ? std::string_view(value.as_string()) : std::string_view();
}

/**
 **/
boost::json::array vector(const glm::vec3& value) {
    return boost::json::array{ value.x, value.y, value.z };
}

/**
 **/
std::vector<std::string> numberFields(scene::item::Item::Kind kind) {
    std::vector<std::string> fields;
    for (const scene::Pose::Property& property : scene::added(kind)) {
        if (std::ranges::find(fields, property.field) == fields.end()) {
            fields.emplace_back(property.field);
        }
    }
    return fields;
}

/**
 **/
void writeNumbers(scene::item::Item::Kind kind, const scene::Pose& pose, boost::json::object* payload) {
    for (const std::string& field : numberFields(kind)) {
        const std::size_t count = width(kind, field);
        if (count == 1) {
            (*payload)[field] = 0.0F;
        } else {
            (*payload)[field] = boost::json::array(count, boost::json::value(0.0F));
        }
    }
    for (const scene::Pose::Property& property : scene::added(kind)) {
        boost::json::value& stored = payload->at(property.field);
        const float value = property.read(pose);
        if (stored.is_array()) {
            stored.as_array()[property.element] = value;
        } else {
            stored = value;
        }
    }
}

/**
 **/
bool readNumbers(scene::item::Item::Kind kind, const boost::json::object& payload, scene::Pose* pose) {
    for (const std::string& field : numberFields(kind)) {
        std::vector<float> read(width(kind, field), 0.0F);
        if (!numbers(payload.at(field), read.size(), read.data())) {
            return false;
        }
        for (const scene::Pose::Property& property : scene::added(kind)) {
            if (property.field == field) {
                property.write(pose, read[property.element]);
            }
        }
    }
    return true;
}

};  // namespace v3d::editor::store
