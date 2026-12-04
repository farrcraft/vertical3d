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

};  // namespace v3d::moya::kernel
