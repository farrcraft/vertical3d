/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Lobe.h>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::bsdf {

/**
 * A direction a model's sample draws, in its closure's frame, and the kind of bounce it makes. A
 * direction of no length is no sample.
 **/
struct Drawn {
    glm::vec3 direction { 0.0F };
    Lobe lobe { Lobe::Glossy };
};

};  // namespace v3d::moya::kernel::bsdf
