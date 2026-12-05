/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/integrate/internal/Options.h>

#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::moya::integrate::internal {

std::uint32_t count(const scene::Scene & scene, const char * name) {
    return static_cast<std::uint32_t>(std::max(scene::option(scene, name).integerArray().front(), 0));
}

};  // namespace v3d::moya::integrate::internal
