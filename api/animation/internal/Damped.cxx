/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Damped.h"

#include <api/animation/constraint/Physics.h>

#include <cmath>

namespace v3d::animation::internal {

namespace {

/**
 * Below this, a term is replaced by the first terms of its series, where its formula divides one
 * rounding error by another.
 **/
constexpr double SMALL = 1e-4;

/**
 * How far a steady push takes something that only damping slows.
 **/
double drift(double rate, double carried, double seconds) {
    return rate * seconds < SMALL ? seconds * seconds * 0.5 : (seconds - carried) / rate;
}

};  // namespace

Damped::Damped(const constraint::Physics::Tuning& tuning, float seconds) {
    const double time = seconds;
    const double stiffness = static_cast<double>(tuning.strength) / tuning.mass;
    const double rate = static_cast<double>(tuning.damping) / tuning.mass;
    const double half = rate * 0.5;
    const double under = stiffness - (half * half);
    const double speed = std::sqrt(std::abs(under));
    // the cosine and the sine over the speed, or their hyperbolic forms, times how far damping has
    // faded them
    double even = std::exp(-half * time);
    double odd = even * time;
    if (speed * time >= SMALL && under > 0.0) {
        odd = even * std::sin(speed * time) / speed;
        even *= std::cos(speed * time);
    } else if (speed * time >= SMALL) {
        const double slow = std::exp(-stiffness / (half + speed) * time);
        const double fast = std::exp(-(half + speed) * time);
        even = (slow + fast) * 0.5;
        odd = (slow - fast) * 0.5 / speed;
    }
    const double kept = even + (half * odd);
    kept_ = static_cast<float>(kept);
    carried_ = static_cast<float>(odd);
    pulled_ = static_cast<float>(-stiffness * odd);
    slowed_ = static_cast<float>(even - (half * odd));
    const bool loose = stiffness * time * time < SMALL * SMALL;
    pushed_ = static_cast<float>(loose ? drift(rate, odd, time) : (1.0 - kept) / stiffness);
}

};  // namespace v3d::animation::internal
