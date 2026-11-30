/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Value.h>

#include <string>
#include <utility>
#include <vector>

namespace v3d::moya::scene::build {

/**
 * The parameters a builder gives an object, each with its value, in the order they are set. A
 * parameter a builder leaves out keeps its kind's fallback.
 **/
typedef std::vector<std::pair<std::string, Value>> Parameters;

};  // namespace v3d::moya::scene::build
