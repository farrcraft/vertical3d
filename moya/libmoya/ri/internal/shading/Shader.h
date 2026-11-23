/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Parameters.h>

#include <string>

namespace v3d::moya::ri::internal::shading {

/**
 * A shader as a request names it. An area light's name is the light's, and its light is the
 * shader that made it.
 **/
struct Shader {
    std::string name{};
    v3d::rib::ParameterList parameters{};
    std::string light{};
};

};  // namespace v3d::moya::ri::internal::shading
