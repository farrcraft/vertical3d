/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string_view>
#include <vector>

#include <boost/json.hpp>

namespace v3d::asset::media::internal {

/**
 * An extension cgltf has no struct for, which it keeps as JSON text on whatever holds it.
 *
 * @param list the extensions of a node, a channel or the file
 * @param count how many there are
 * @param name the extension's name, as "V3D_rig"
 * @return the extension's object, nothing when it is absent, or why not: its text is not a JSON
 *         object
 **/
std::expected<std::optional<boost::json::object>, v3d::type::Failure> extension(const cgltf_extension* list, cgltf_size count, std::string_view name);

/**
 * Every component of every element of an accessor, as floats.
 **/
std::vector<float> floats(const cgltf_accessor& accessor);

};  // namespace v3d::asset::media::internal
