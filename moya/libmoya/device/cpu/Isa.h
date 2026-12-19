/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstdint>

/**
 * What the CPU's libraries share with libmoya: the node layout the CPU traverses, the traversal,
 * and each library's table of entry points. Each library builds its own instruction set's code
 * from these headers, which hold no instruction-specific type.
 **/
namespace v3d::moya::device::cpu {

#if defined(__aarch64__) || defined(_M_ARM64)

/**
 * An instruction set the CPU's fused path is built for. On arm64 there is one, Advanced SIMD,
 * which every arm64 processor has.
 **/
enum class Isa : std::uint8_t {
    Neon
};

/** The instruction sets the CPU's libraries are built for on this processor's architecture. **/
inline constexpr std::array kIsas { Isa::Neon };

#else

/**
 * An instruction set the CPU's fused path is built for, oldest first. Each is the x86-64 level
 * of the same name's newest extension: SSE4.2 is x86-64-v2, AVX2 is x86-64-v3, and AVX-512 is
 * x86-64-v4.
 **/
enum class Isa : std::uint8_t {
    Sse42,
    Avx2,
    Avx512
};

/**
 * The instruction sets the CPU's libraries are built for on this processor's architecture, oldest
 * first.
 **/
inline constexpr std::array kIsas { Isa::Sse42, Isa::Avx2, Isa::Avx512 };

#endif

/** The oldest instruction set of this architecture, which every processor of it runs. **/
inline constexpr Isa kOldestIsa = kIsas.front();

/** The newest instruction set of this architecture. **/
inline constexpr Isa kNewestIsa = kIsas.back();

};  // namespace v3d::moya::device::cpu
