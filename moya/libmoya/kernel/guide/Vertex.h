/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/spectrum/Spectrum.h>

#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::guide {

/**
 * A point a path scattered from, as the guiding field trains on it once the path ends.
 *
 * - leaf is the field's leaf the point is in.
 * - direction is the one the path left along, towards the light it then gathered.
 * - before is the light the path had gathered when it left the point.
 * - reached is the throughput the path carried along the direction before Russian roulette,
 *   times the density the direction was drawn with.
 **/
struct Vertex {
    std::uint32_t leaf { 0 };
    glm::vec3 direction { 0.0F };
    spectrum::SampledSpectrum before { 0.0F };
    spectrum::SampledSpectrum reached { 0.0F };
};

};  // namespace v3d::moya::kernel::guide
