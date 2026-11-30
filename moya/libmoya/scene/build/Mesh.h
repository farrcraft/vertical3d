/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <cstdint>
#include <vector>

namespace v3d::moya::scene::build {

/** A mesh of faces: its points, the count of each face's corners, and each corner's point. **/
struct Mesh {
    Value points { Value::points({}) };
    std::vector<std::int32_t> vertices{};
    std::vector<std::int32_t> indices{};

    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
