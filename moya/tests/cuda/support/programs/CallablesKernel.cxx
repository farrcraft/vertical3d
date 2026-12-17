/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// The callables the pipeline cases link, compiled by nvcc to PTX and never by the host's
// compiler. moya_one is defined by OneKernel.cxx's module alone, so a pipeline finds it there.

#include <cstdint>

extern "C" {

__device__ std::uint32_t moya_one();

/** Twice the index it is given. **/
__device__ std::uint32_t __direct_callable__moya_twice(std::uint32_t index) {
    return index * 2U;
}

/** The index it is given and one more, from the other module. **/
__device__ std::uint32_t __direct_callable__moya_more(std::uint32_t index) {
    return index + moya_one();
}
}
