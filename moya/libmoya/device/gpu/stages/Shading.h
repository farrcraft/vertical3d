/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// A CUDA device's groups of OSL shaders, each run as a direct callable of the pipeline. Compiled
// by nvcc alone.

#include <moya/libmoya/device/gpu/stages/Vendor.h>

#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/osl/Point.h>
#include <moya/libmoya/kernel/osl/State.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <cstdint>

#if defined(__CUDACC__) && !defined(__HIP__)

namespace v3d::moya::device::gpu::stages {

/**
 * A group runs in three direct calls. The services' first callable makes OSL's globals of the
 * point, the group's callable runs it, and the services' second flattens a group of closures' Ci.
 * The closures are allocated from kernel::osl::kClosureBytes on the stack, and a closure past
 * their end is dropped. The group's data lies on its callable's own stack, so it is given none. A
 * texture() reads this access's pages, and a page missing marks the item missed, as any lookup's
 * does.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the inputs, then the outputs
MOYA_KERNEL inline bool Textures::shade([[maybe_unused]] std::uint32_t group, [[maybe_unused]] const kernel::surface::Surfaces & surfaces,
    [[maybe_unused]] const kernel::surface::ShadingPoint & point, [[maybe_unused]] const float * inputs, [[maybe_unused]] std::uint32_t count,
    [[maybe_unused]] float * out, [[maybe_unused]] std::uint32_t size) const {
#if defined(__CUDA_ARCH__)
    if (groups == nullptr) {
        return false;
    }
    const kernel::osl::Group * found = groups->runnable(group, count, size);
    if (found == nullptr) {
        return false;
    }
    std::uint32_t data[kernel::osl::kMostGroupFloats];
    for (std::uint32_t i = 0; i < count; ++i) {
        data[i] = kernel::osl::userValue(inputs[i], groups->integerInputs[found->inputs + i] != 0U);
    }
    alignas(16) std::uint8_t closures[kernel::osl::kClosureBytes];
    kernel::osl::State state;
    state.scene = &groups->scene;
    state.point = &point;
    state.textures = this;
    state.closures = closures;
    state.capacity = kernel::osl::kClosureBytes;
    const kernel::osl::Point at = kernel::osl::pointOf(surfaces, point);
    alignas(16) std::uint8_t globals[kernel::osl::kGlobalsBytes];
    optixDirectCall<void, const void *, void *, void *>(kernel::osl::kGlobalsCallable, &at, &state, globals);

    std::uint32_t written[kernel::osl::kMostGroupFloats];
    optixDirectCall<void, void *, void *, void *, void *, int, void *>(found->callable, globals, nullptr, data, written, 0, nullptr);
    std::uint32_t place = 0;
    for (std::uint32_t i = 0; i < found->outputCount; ++i) {
        const kernel::osl::Groups::Output & output = groups->outputs[found->outputs + i];
        for (std::uint32_t j = 0; j < output.floats; ++j, ++place) {
            out[place] = kernel::osl::outputValue(written[place], output.integer != 0U);
        }
    }
    if (found->closures != 0U) {
        optixDirectCall<void, const void *, float *>(kernel::osl::kFlattenCallable, globals, out + place);
    }
    return true;
#else
    return false;
#endif
}

};  // namespace v3d::moya::device::gpu::stages

#endif
