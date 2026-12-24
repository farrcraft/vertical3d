/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigFields.h"

#include <api/type/Failure.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>

namespace v3d::asset::media::internal {

std::string called(const cgltf_data& data, const cgltf_node& node) {
    if (node.name != nullptr && node.name[0] != '\0') {
        return "'" + std::string(node.name) + "'";
    }
    return "node " + std::to_string(cgltf_node_index(&data, &node));
}

Read<double> numberOr(const boost::json::object& object, std::string_view key, double fallback, const std::string& what) {
    const boost::json::value* value = object.if_contains(key);
    if (value == nullptr) {
        return fallback;
    }
    if (!value->is_number()) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is not a number");
    }
    return value->to_number<double>();
}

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

Read<std::int64_t> integerOr(const boost::json::object& object, std::string_view key, std::int64_t fallback, const std::string& what) {
    const boost::json::value* value = object.if_contains(key);
    if (value == nullptr) {
        return fallback;
    }
    if (value->is_int64()) {
        return value->as_int64();
    }
    if (value->is_uint64() && value->as_uint64() <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return static_cast<std::int64_t>(value->as_uint64());
    }
    return v3d::type::fail(what + "'s " + std::string(key) + " is not a whole number");
}

Read<bool> boolOr(const boost::json::object& object, std::string_view key, bool fallback, const std::string& what) {
    const boost::json::value* value = object.if_contains(key);
    if (value == nullptr) {
        return fallback;
    }
    if (!value->is_bool()) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is not true or false");
    }
    return value->as_bool();
}

Read<std::optional<std::string>> text(const boost::json::object& object, std::string_view key, const std::string& what) {
    const boost::json::value* value = object.if_contains(key);
    if (value == nullptr) {
        return std::nullopt;
    }
    if (!value->is_string()) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is not a string");
    }
    return std::string(value->as_string());
}

Read<std::optional<std::vector<float>>> numbers(const boost::json::object& object, std::string_view key, std::size_t count, const std::string& what) {
    const boost::json::value* value = object.if_contains(key);
    if (value == nullptr) {
        return std::nullopt;
    }
    const boost::json::array* array = value->if_array();
    if (array == nullptr || (count != 0 && array->size() != count)) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is not " + (count != 0 ? std::to_string(count) + " numbers" : "an array of numbers"));
    }
    std::vector<float> found;
    for (const boost::json::value& item : *array) {
        if (!item.is_number()) {
            return v3d::type::fail(what + "'s " + std::string(key) + " holds something that is not a number");
        }
        found.push_back(static_cast<float>(item.to_number<double>()));
    }
    return found;
}

Read<std::vector<const cgltf_node*>> nodesAt(const cgltf_data& data, const boost::json::object& object, std::string_view key, const std::string& what) {
    std::vector<const cgltf_node*> found;
    const boost::json::value* value = object.if_contains(key);
    if (value == nullptr) {
        return found;
    }
    const boost::json::array* array = value->if_array();
    if (array == nullptr) {
        return v3d::type::fail(what + "'s " + std::string(key) + " is not an array of nodes");
    }
    for (const boost::json::value& item : *array) {
        if (!item.is_int64() || item.as_int64() < 0 || static_cast<std::uint64_t>(item.as_int64()) >= data.nodes_count) {
            return v3d::type::fail(what + "'s " + std::string(key) + " names a node the file does not hold");
        }
        found.push_back(&data.nodes[item.as_int64()]);
    }
    return found;
}

};  // namespace v3d::asset::media::internal
