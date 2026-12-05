/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/integrate/media/Media.h>
#include <moya/libmoya/kernel/integrate/shadow/Sent.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

#include <cstdint>

#include <glm/vec2.hpp>

/**
 * The fields of a shadow ray's state, declared once as a type and a name each, as the path's are.
 * A light sample makes the state, the shadow ray is traced from it, and what passes is weighed by
 * it. The CPU traces the ray as soon as the state is made, and a GPU queues it.
 *
 * - pixel, sample, bounces, wavelengths, weight, expression, throughput and chances are those of
 *   the path that took the light sample, when it took it.
 * - ray is the shadow ray, and media the closed surfaces it starts inside.
 * - light is the light the sample picked, and emitted what it sends towards the point.
 * - density is the chance of picking the light times the density of the point drawn on it, and
 *   weighed is one when that density is weighed against each scatterer's by the power heuristic.
 * - sent is what each scatterer sends towards the light.
 * - slot is the slot of the path that made it, where the light it gathers is recorded.
 **/
#define MOYA_SHADOW_FIELDS(FIELD)                                      \
    FIELD(glm::uvec2, pixel)                                           \
    FIELD(std::uint32_t, sample)                                       \
    FIELD(std::uint32_t, bounces)                                      \
    FIELD(::v3d::moya::kernel::spectrum::SampledWavelengths, wavelengths) \
    FIELD(float, weight)                                               \
    FIELD(std::uint32_t, expression)                                   \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, throughput)  \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, chances)     \
    FIELD(::v3d::moya::kernel::geometry::Ray, ray)                     \
    FIELD(::v3d::moya::kernel::integrate::media::Media, media)         \
    FIELD(std::uint32_t, light)                                        \
    FIELD(::v3d::moya::kernel::spectrum::SampledSpectrum, emitted)     \
    FIELD(float, density)                                              \
    FIELD(std::uint32_t, weighed)                                      \
    FIELD(::v3d::moya::kernel::integrate::shadow::Sent, sent)                  \
    FIELD(std::uint32_t, slot)

namespace v3d::moya::kernel::integrate::shadow {

/** A shadow ray's state as the CPU lays it out: one structure, on the thread that made it. **/
struct State {
#define MOYA_SHADOW_MEMBER(type, name) type name {};
    MOYA_SHADOW_FIELDS(MOYA_SHADOW_MEMBER)
#undef MOYA_SHADOW_MEMBER
};

};  // namespace v3d::moya::kernel::integrate::shadow
