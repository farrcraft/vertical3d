/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Curves.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

namespace v3d::moya::scene::build {

Parameters Curves::parameters() const {
    Parameters made { { "P", points }, { "vertices", Value::integers(vertices) }, { "type", Value::string(cubic ? "cubic" : "linear") },
        { "wrap", Value::string(periodic ? "periodic" : "nonperiodic") }, { "basis", Value::string(basis) },
        { "profile", Value::string(round ? "round" : "flat") } };
    if (!widths.empty()) {
        made.emplace_back("width", Value::floats(widths));
    }
    if (constantWidth) {
        made.emplace_back("constantWidth", Value::number(*constantWidth));
    }
    return made;
}

};  // namespace v3d::moya::scene::build
