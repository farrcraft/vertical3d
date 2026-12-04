/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GpuChoice.h"

#include <charconv>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace v3d::moya::device {

namespace {

/** The name of a back end, as gpuNamed() reads it. **/
std::string_view backendName(Backend backend) {
    return backend == Backend::Hip ? "hip" : "cuda";
}

};  // namespace

std::optional<GpuChoice> gpuNamed(std::string_view name) {
    const std::size_t colon = name.find(':');
    const std::string_view backend = name.substr(0, colon);
    GpuChoice out;
    if (backend == "cuda") {
        out.backend = Backend::Cuda;
    } else if (backend == "hip") {
        out.backend = Backend::Hip;
    } else {
        return std::nullopt;
    }
    if (colon == std::string_view::npos) {
        return out;
    }
    const std::string_view index = name.substr(colon + 1);
    const char * const end = std::to_address(index.end());
    const std::from_chars_result read = std::from_chars(std::to_address(index.begin()), end, out.index);
    if (index.empty() || read.ec != std::errc() || read.ptr != end) {
        return std::nullopt;
    }
    return out;
}

std::string nameOf(GpuChoice choice) {
    return std::string(backendName(choice.backend)) + ":" + std::to_string(choice.index);
}

};  // namespace v3d::moya::device
