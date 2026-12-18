/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/guide/Vertex.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/spectrum/Colorimetry.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>

#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::guide {

/**
 * The most points a path keeps for the guiding field: as many as the bounces a path makes until
 * the options set its depth. A path that scatters from more trains on its first ones alone.
 **/
inline constexpr std::uint32_t kMostVertices = 12;

/**
 * The points a path scattered from that the guiding field trains on, in the order it met them, and
 * how many it holds.
 **/
struct Vertices {
    std::uint32_t count { 0 };
    Vertex at[kMostVertices] {};

    /**
     * Keeps a point the path leaves along a direction, while the path holds fewer than
     * kMostVertices. gathered is the light the path has gathered so far. reached is its
     * throughput along the direction before Russian roulette, times the density the direction was
     * drawn with.
     **/
    MOYA_KERNEL void keep(const Field & field, const glm::vec3 & point, const glm::vec3 & direction, const spectrum::SampledSpectrum & gathered,
        const spectrum::SampledSpectrum & reached) {
        if (count >= kMostVertices) {
            return;
        }
        at[count] = Vertex { .leaf = field.leafAt(point), .direction = direction, .before = gathered, .reached = reached };
        ++count;
    }

    /**
     * Adds a training sample to the field for each point, once the path has ended with the light
     * it gathered. Its weight is the luminance of the light that arrived along its direction, over
     * the density that direction was drawn with. At each wavelength, that is the light the path
     * gathered after it left the point over what it reached. A wavelength it reached nothing at
     * weighs nothing.
     **/
    MOYA_KERNEL void train(const Field & field, const spectrum::SampledSpectrum & gathered, const spectrum::SampledWavelengths & wavelengths) const {
        for (std::uint32_t i = 0; i < count; ++i) {
            const Vertex & vertex = at[i];
            const spectrum::SampledSpectrum arrived = spectrum::safeDivide(gathered - vertex.before, vertex.reached);
            field.train(vertex.leaf, vertex.direction, spectrum::toXyz(arrived, wavelengths).y);
        }
    }
};

};  // namespace v3d::moya::kernel::guide
