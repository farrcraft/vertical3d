/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// A function another module of the pipeline cases calls, compiled by nvcc to PTX and never by the
// host's compiler.

#include <cstdint>

extern "C" {

__device__ std::uint32_t moya_one() {
    return 1U;
}

/** Answers 7, and keeps the module in a pipeline. **/
__device__ std::uint32_t __direct_callable__moya_seven(std::uint32_t /* index */) {
    return 7U;
}
}
