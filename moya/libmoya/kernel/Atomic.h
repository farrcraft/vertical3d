/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

#if !defined(__CUDACC__) && !defined(__HIP__)
#include <atomic>
#endif

namespace v3d::moya::kernel {

/**
 * Adds a value to a 64-bit integer that other threads add to at the same time. Integer sums are
 * exact, so the total is the same whatever order the additions come in. Nothing is ordered around
 * the addition: what reads the total waits for every thread that adds to it to finish first.
 *
 * A GPU adds through its own atomicAdd, which a HIP source declares by including HIP's runtime
 * before this header, and nvcc and LLVM's Clang declare for CUDA themselves. The CPU adds through
 * std::atomic_ref.
 **/
MOYA_KERNEL inline void addAtomic(std::uint64_t & to, std::uint64_t value) {
#if defined(__CUDACC__) || defined(__HIP__)
    // a GPU's atomicAdd takes the integer type of its own compiler
    static_assert(sizeof(std::uint64_t) == sizeof(unsigned long long));  // NOLINT(runtime/int)
    atomicAdd(reinterpret_cast<unsigned long long *>(&to), static_cast<unsigned long long>(value));  // NOLINT(runtime/int)
#else
    std::atomic_ref<std::uint64_t>(to).fetch_add(value, std::memory_order_relaxed);
#endif
}

};  // namespace v3d::moya::kernel
