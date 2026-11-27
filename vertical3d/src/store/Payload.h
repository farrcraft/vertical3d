/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <initializer_list>
#include <string>
#include <string_view>

#include <boost/json.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store {

/**
 * Check that a payload has exactly these keys.
 * @return nothing, or a failure that names the key that is missing, or says there is one too many
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> exactly(const boost::json::object& payload, std::initializer_list<const char*> keys);

/**
 * Read a finite number, or an array of count of them, from a payload whose keys have been
 * checked.
 *
 * @return false when the value is not a number, or not an array of count finite numbers
 **/
bool numbers(const boost::json::value& value, std::size_t count, float* out);

/**
 * @return a payload's string, or nothing when the value is not one
 **/
std::string_view word(const boost::json::value& value);

/**
 * A vector as a payload holds it: an array of three numbers.
 **/
boost::json::array vector(const glm::vec3& value);

};  // namespace v3d::editor::store
