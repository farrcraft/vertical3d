/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Parameter.h>

#include <string>

namespace v3d::moya::osl {

std::string Parameter::written() const {
    if (length == kAnyLength) {
        return type + "[]";
    }
    return length == 0 ? type : type + "[" + std::to_string(length) + "]";
}

};  // namespace v3d::moya::osl
