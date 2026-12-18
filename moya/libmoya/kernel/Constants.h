/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::kernel {

/** Pi: half a turn, in radians. **/
inline constexpr float kPi = 3.14159265358979323846F;

/** Twice pi: a whole turn, in radians. **/
inline constexpr float kTwoPi = 6.28318530717958647692F;

/** Half pi: a quarter turn, in radians. **/
inline constexpr float kHalfPi = 1.57079632679489661923F;

/** A quarter of pi: an eighth of a turn, in radians. **/
inline constexpr float kQuarterPi = 0.785398163397448309616F;

/** One over pi. **/
inline constexpr float kInversePi = 0.318309886183790671538F;

/** The label of an event that carries none, such as a light in no group or a closure of none. **/
inline constexpr std::uint32_t kNoLabel = 0xFFFFFFFFU;

};  // namespace v3d::moya::kernel
