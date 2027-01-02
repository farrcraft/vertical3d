/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Arguments.h"

#include "Parameter.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::script {

namespace {

/**
 * @return whether a value is an array, and each value in it is of a kind
 **/
bool every(const boost::json::value& value, const std::function<bool(const boost::json::value& each)>& kind) {
    return value.is_array() && std::all_of(value.as_array().begin(), value.as_array().end(), kind);
}

/**
 * @return whether a value is an array of strings only
 **/
bool strings(const boost::json::value& value) {
    return every(value, [](const boost::json::value& each) { return each.is_string(); });
}

/**
 * @return whether a value is an array of finite numbers only, whose length is within bounds
 **/
bool list(const boost::json::value& value, const std::pair<std::size_t, std::size_t>& length) {
    return value.is_array() && value.as_array().size() >= length.first && value.as_array().size() <= length.second &&
        std::all_of(value.as_array().begin(), value.as_array().end(),
            [](const boost::json::value& each) { return each.is_number() && std::isfinite(each.to_number<double>()); });
}

/**
 * @return whether a value is an integer an int holds. A script's whole numbers arrive as
 *         integers, and a number written with a fraction or an exponent does not
 **/
bool whole(const boost::json::value& value) {
    if (value.is_int64()) {
        return value.as_int64() >= std::numeric_limits<int>::min() && value.as_int64() <= std::numeric_limits<int>::max();
    }
    return value.is_uint64() && value.as_uint64() <= static_cast<std::uint64_t>(std::numeric_limits<int>::max());
}

/**
 * @return what a value of a type is, as a refusal says it
 **/
std::string_view described(Type type) {
    switch (type) {
        case Type::Boolean:
            return "true or false";
        case Type::Number:
            return "a number";
        case Type::Integer:
            return "a whole number";
        case Type::Vector:
            return "a list of three numbers";
        case Type::Vectors:
            return "a list of lists of three numbers";
        case Type::Pair:
            return "a list of two numbers";
        case Type::Pairs:
            return "a list of pairs of numbers";
        case Type::Numbers:
            return "a list of two, three or four numbers";
        case Type::Integers:
            return "a list of whole numbers";
        case Type::Text:
            return "text";
        case Type::Texts:
            return "a list of text";
        case Type::Item:
            return "an item's name";
        case Type::Items:
            return "a list of item names";
        case Type::Parts:
            return "a list of parts";
        case Type::Keys:
            return "a list of keys";
    }
    return "";
}

/**
 * @return whether a value is of a type
 **/
bool fits(const boost::json::value& value, Type type) {
    switch (type) {
        case Type::Boolean:
            return value.is_bool();
        case Type::Number:
            return value.is_number() && std::isfinite(value.to_number<double>());
        case Type::Integer:
            return whole(value);
        case Type::Vector:
            return list(value, { 3, 3 });
        case Type::Vectors:
            return every(value, [](const boost::json::value& each) { return list(each, { 3, 3 }); });
        case Type::Pair:
            return list(value, { 2, 2 });
        case Type::Pairs:
            return every(value, [](const boost::json::value& each) { return list(each, { 2, 2 }); });
        case Type::Numbers:
            return list(value, { 2, 4 });
        case Type::Integers:
            return every(value, whole);
        case Type::Text:
        case Type::Item:
            return value.is_string();
        case Type::Texts:
        case Type::Items:
        case Type::Parts:
        case Type::Keys:
            return strings(value);
    }
    return false;
}

};  // namespace

/**
 **/
double decimal(float value) {
    std::array<char, 32> digits{};
    const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), value);
    if (written.ec != std::errc()) {
        return value;
    }
    double read = 0.0;
    const std::from_chars_result parsed = std::from_chars(digits.data(), written.ptr, read);
    return parsed.ec == std::errc() ? read : static_cast<double>(value);
}

/**
 **/
Arguments::Arguments(boost::json::object given) :
    values_(std::move(given)) {
}

/**
 **/
std::optional<std::string> Arguments::check(const boost::json::object& given, const std::vector<Parameter>& parameters) {
    for (const auto& [key, value] : given) {
        const auto parameter = std::find_if(parameters.begin(), parameters.end(),
            [&key](const Parameter& each) { return each.name == std::string_view(key); });
        if (parameter == parameters.end()) {
            return "it takes no argument called " + std::string(key);
        }
        if (!fits(value, parameter->type)) {
            return std::string(key) + " is " + std::string(described(parameter->type));
        }
    }
    return std::nullopt;
}

/**
 **/
bool Arguments::boolean(std::string_view name, const std::function<bool()>& fill) {
    if (const boost::json::value* value = values_.if_contains(name)) {
        return value->as_bool();
    }
    const bool filled = fill();
    values_[name] = filled;
    return filled;
}

/**
 **/
double Arguments::number(std::string_view name, const std::function<double()>& fill) {
    if (const boost::json::value* value = values_.if_contains(name)) {
        return value->to_number<double>();
    }
    const double filled = fill();
    values_[name] = filled;
    return filled;
}

/**
 **/
int Arguments::integer(std::string_view name, const std::function<int()>& fill) {
    if (const boost::json::value* value = values_.if_contains(name)) {
        return value->to_number<int>();
    }
    const int filled = fill();
    values_[name] = filled;
    return filled;
}

/**
 **/
std::string Arguments::text(std::string_view name, const std::function<std::string()>& fill) {
    if (const boost::json::value* value = values_.if_contains(name)) {
        return std::string(value->as_string());
    }
    std::string filled = fill();
    values_[name] = boost::json::string(filled);
    return filled;
}

/**
 **/
glm::vec3 Arguments::vector(std::string_view name, const std::function<glm::vec3()>& fill) {
    if (const boost::json::value* value = values_.if_contains(name)) {
        const boost::json::array& given = value->as_array();
        return { given[0].to_number<float>(), given[1].to_number<float>(), given[2].to_number<float>() };
    }
    const glm::vec3 filled = fill();
    values_[name] = boost::json::array{ decimal(filled.x), decimal(filled.y), decimal(filled.z) };
    return filled;
}

/**
 **/
std::vector<float> Arguments::numbers(std::string_view name) const {
    std::vector<float> given;
    if (const boost::json::value* value = values_.if_contains(name)) {
        for (const boost::json::value& each : value->as_array()) {
            given.push_back(each.to_number<float>());
        }
    }
    return given;
}

/**
 **/
std::vector<int> Arguments::integers(std::string_view name) const {
    std::vector<int> given;
    if (const boost::json::value* value = values_.if_contains(name)) {
        for (const boost::json::value& each : value->as_array()) {
            given.push_back(each.to_number<int>());
        }
    }
    return given;
}

/**
 **/
std::vector<int> Arguments::integers(std::string_view name, const std::function<std::vector<int>()>& fill) {
    if (!has(name)) {
        boost::json::array kept;
        for (const int each : fill()) {
            kept.emplace_back(each);
        }
        values_[name] = std::move(kept);
    }
    return integers(name);
}

/**
 **/
std::vector<glm::vec2> Arguments::pairs(std::string_view name) const {
    std::vector<glm::vec2> given;
    if (const boost::json::value* value = values_.if_contains(name)) {
        for (const boost::json::value& each : value->as_array()) {
            given.emplace_back(each.at(0).to_number<float>(), each.at(1).to_number<float>());
        }
    }
    return given;
}

/**
 **/
std::vector<glm::vec3> Arguments::vectors(std::string_view name) const {
    std::vector<glm::vec3> given;
    if (const boost::json::value* value = values_.if_contains(name)) {
        for (const boost::json::value& each : value->as_array()) {
            given.emplace_back(each.at(0).to_number<float>(), each.at(1).to_number<float>(), each.at(2).to_number<float>());
        }
    }
    return given;
}

/**
 **/
std::vector<std::string> Arguments::names(std::string_view name, const std::function<std::vector<std::string>()>& fill) {
    if (const boost::json::value* value = values_.if_contains(name)) {
        std::vector<std::string> given;
        for (const boost::json::value& each : value->as_array()) {
            given.emplace_back(each.as_string());
        }
        return given;
    }
    std::vector<std::string> filled = fill();
    boost::json::array kept;
    for (const std::string& each : filled) {
        kept.emplace_back(boost::json::string(each));
    }
    values_[name] = std::move(kept);
    return filled;
}

/**
 **/
bool Arguments::has(std::string_view name) const {
    return values_.contains(name);
}

/**
 **/
const boost::json::object& Arguments::values() const noexcept {
    return values_;
}

};  // namespace v3d::editor::script
