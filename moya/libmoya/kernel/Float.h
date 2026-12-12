/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>

#include <cmath>

// The standard's functions of a float that nvcc builds for the host alone, given on every device.
// Kernel code calls these in place of std::isnan, std::isinf, std::isfinite and std::copysign:
// nvcc with MSVC's standard library builds those for the host, and a kernel that reaches one
// fails its device compile. CUDA's own functions of the same names in the global namespace are
// built for the device. Every other function of <cmath> that kernel code calls is built for both.
//
// Kernel code that LLVM's Clang compiles into moya's services to OSL calls largerOf(), smallerOf()
// and log2Of() in place of std::fmax, std::fmin and std::log2. Clang's CUDA headers give the float
// overloads of those as functions the services' module then calls and never defines.

namespace v3d::moya::kernel {

/** Whether a value is not a number. **/
MOYA_KERNEL inline bool isNan(float value) {
#ifdef __CUDACC__
    return ::isnan(value);
#else
    return std::isnan(value);
#endif
}

/** Whether a value is infinite, of either sign. **/
MOYA_KERNEL inline bool isInfinite(float value) {
#ifdef __CUDACC__
    return ::isinf(value);
#else
    return std::isinf(value);
#endif
}

/** Whether a value is neither infinite nor not a number. **/
MOYA_KERNEL inline bool isFinite(float value) {
#ifdef __CUDACC__
    return ::isfinite(value);
#else
    return std::isfinite(value);
#endif
}

/** A value of the magnitude of one and the sign of another. **/
MOYA_KERNEL inline float copySign(float magnitude, float sign) {
#ifdef __CUDACC__
    return ::copysignf(magnitude, sign);
#else
    return std::copysign(magnitude, sign);
#endif
}

/** The larger of two values, or the one that is a number where the other is not. **/
MOYA_KERNEL inline float largerOf(float one, float other) {
#ifdef __CUDACC__
    return ::fmaxf(one, other);
#else
    return std::fmax(one, other);
#endif
}

/** The smaller of two values, or the one that is a number where the other is not. **/
MOYA_KERNEL inline float smallerOf(float one, float other) {
#ifdef __CUDACC__
    return ::fminf(one, other);
#else
    return std::fmin(one, other);
#endif
}

/** The base 2 logarithm of a value. **/
MOYA_KERNEL inline float log2Of(float value) {
#ifdef __CUDACC__
    return ::log2f(value);
#else
    return std::log2(value);
#endif
}

};  // namespace v3d::moya::kernel
