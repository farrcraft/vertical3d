/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>

// The fields of V3D_rig. Each is read with a reason that names what holds it when the field is
// not of the kind the extension gives it. A key may be absent, and then the fallback is taken.
namespace v3d::interchange::rig {

/**
 * A field read, or why it could not be.
 **/
template <typename T>
using Read = std::expected<T, v3d::type::Failure>;

/**
 * The name of a node, quoted, or its index when it has none, for a reason that names it.
 **/
std::string called(const cgltf_data& data, const cgltf_node& node);

/**
 * The first of several reads that failed, or nothing when all of them succeeded.
 **/
template <typename... T>
std::optional<v3d::type::Failure> failed(const Read<T>&... reads) {
    std::optional<v3d::type::Failure> first;
    const auto check = [&first](const auto& read) {
        if (!first && !read) {
            first = read.error();
        }
    };
    (check(reads), ...);
    return first;
}

/**
 * A number, or the fallback when the key is absent.
 *
 * @param object holds the field
 * @param key the name of the field
 * @param fallback the value when the key is absent
 * @param what names what holds the field, for the reason it is refused
 **/
Read<double> numberOr(const boost::json::object& object, std::string_view key, double fallback, const std::string& what);

/**
 * A number a float can hold, or nothing when the key is absent.
 **/
Read<std::optional<float>> floatAt(const boost::json::object& object, std::string_view key, const std::string& what);

/**
 * A whole number, or the fallback when the key is absent.
 **/
Read<std::int64_t> integerOr(const boost::json::object& object, std::string_view key, std::int64_t fallback, const std::string& what);

/**
 * A boolean, or the fallback when the key is absent.
 **/
Read<bool> boolOr(const boost::json::object& object, std::string_view key, bool fallback, const std::string& what);

/**
 * A string, or nothing when the key is absent.
 **/
Read<std::optional<std::string>> text(const boost::json::object& object, std::string_view key, const std::string& what);

/**
 * An array of numbers of a given length, or nothing when the key is absent.
 **/
Read<std::optional<std::vector<float>>> numbers(const boost::json::object& object, std::string_view key, std::size_t count, const std::string& what);

/**
 * The nodes an array of indices names, each in the file, or an empty list when the key is
 * absent.
 **/
Read<std::vector<const cgltf_node*>> nodesAt(const cgltf_data& data, const boost::json::object& object, std::string_view key, const std::string& what);

/**
 * Each object of an array, read by a function, or an empty list when the array is absent.
 *
 * @param holder holds the array
 * @param key the name of the array
 * @param what names one of the array's items, before its index
 * @param read reads one item, and is given its object and its name for a refusal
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

};  // namespace v3d::interchange::rig
