/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Output.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <string>

namespace v3d::moya::scene::build {

Parameters Output::parameters() const {
    std::string format = file.ends_with(".png") ? "png" : "exr";
    if (written == Written::Framebuffer) {
        format = "framebuffer";
    } else if (written == Written::Deep) {
        format = "deepexr";
    }
    return { { "file", Value::string(file) }, { "format", Value::string(format) } };
}

};  // namespace v3d::moya::scene::build
