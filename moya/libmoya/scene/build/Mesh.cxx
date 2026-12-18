/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mesh.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

namespace v3d::moya::scene::build {

const char * Mesh::kind() const {
    return subdivision ? "subdivision" : "mesh";
}

Parameters Mesh::parameters() const {
    Parameters made { { "P", points }, { "vertices", Value::integers(vertices) }, { "indices", Value::integers(indices) } };
    if (subdivision) {
        made.emplace_back("scheme", Value::string(subdivision->scheme));
        made.emplace_back("creases", Value::integers(subdivision->creases));
        made.emplace_back("creaseLengths", Value::integers(subdivision->creaseLengths));
        made.emplace_back("creaseSharpness", Value::floats(subdivision->creaseSharpness));
        made.emplace_back("corners", Value::integers(subdivision->corners));
        made.emplace_back("cornerSharpness", Value::floats(subdivision->cornerSharpness));
        made.emplace_back("holes", Value::integers(subdivision->holes));
        made.emplace_back("boundary", Value::string(subdivision->boundary));
    }
    return made;
}

};  // namespace v3d::moya::scene::build
