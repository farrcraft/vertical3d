/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace v3d::moya::device {

/** A GPU back end. **/
enum class Backend : std::uint8_t { Cuda, Hip };

/** A GPU a machine chooses: a back end, and the index of one of that back end's GPUs. **/
struct GpuChoice {
    Backend backend { Backend::Cuda };
    std::uint32_t index { 0 };

    bool operator==(const GpuChoice &) const = default;
};

/**
 * The GPU a name gives, or nothing for a name that is not one. A name is a back end, `cuda` or
 * `hip`, with an optional index among its GPUs after a colon, such as `cuda:1`. Without an index
 * it is the back end's first GPU.
 **/
std::optional<GpuChoice> gpuNamed(std::string_view name);

/** The name of a GPU, as gpuNamed() reads it, with its index. **/
std::string nameOf(GpuChoice choice);

};  // namespace v3d::moya::device
