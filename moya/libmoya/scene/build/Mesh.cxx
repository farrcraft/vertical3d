/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mesh.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

namespace v3d::moya::scene::build {

Parameters Mesh::parameters() const {
    return { { "P", points }, { "vertices", Value::integers(vertices) }, { "indices", Value::integers(indices) } };
}

};  // namespace v3d::moya::scene::build
