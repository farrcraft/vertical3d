/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>

namespace v3d::moya::integrate::internal {

/** An integer option, held to zero or more. **/
std::uint32_t count(const scene::Scene & scene, const char * name);

};  // namespace v3d::moya::integrate::internal
