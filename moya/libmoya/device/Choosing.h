/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <string>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::device {

/** The name of the environment variable that chooses the GPU, which every host reads. **/
inline constexpr const char * kGpuVariable = "MOYA_GPU";

/** How a process's devices choose the GPU, and where each back end's library is. **/
struct Choosing {
    /**
     * The GPU chosen, as gpuNamed() reads it, or empty to take the first GPU of the first back end
     * that opens, trying CUDA and then HIP.
     **/
    std::string gpu;

    /** The CUDA library, or nothing where there is no CUDA back end. **/
    std::optional<boost::filesystem::path> cuda;

    /** The HIP library, or nothing where there is no HIP back end. **/
    std::optional<boost::filesystem::path> hip;

    /**
     * The machine's choosing: the GPU the environment variable names, and the library beside the
     * running executable of each back end the build has.
     **/
    static Choosing machine();
};

};  // namespace v3d::moya::device
