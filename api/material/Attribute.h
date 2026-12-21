/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::material {

/** A mesh's attribute read by its name, as MaterialX's geompropvalue reads it. **/
struct Attribute {
    std::string name {};

    bool operator==(const Attribute&) const = default;
};

};  // namespace v3d::material
