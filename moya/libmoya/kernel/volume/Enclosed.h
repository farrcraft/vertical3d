/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/volume/Medium.h>

namespace v3d::moya::kernel::volume {

/**
 * The medium a surface encloses where a path crosses into it, as a material whose medium is shaded
 * gives it there. index is the index of refraction inside, or zero where the material's own holds.
 **/
struct Enclosed {
    Medium medium;
    float index { 0.0F };
};

};  // namespace v3d::moya::kernel::volume
