/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fades.h"

#include <cmath>

#include <boost/shared_ptr.hpp>

#include "Curve.h"

namespace v3d::animation {

namespace {

/**
 * A fade's length, with one that is negative or not finite as 0.
 **/
float held(float seconds) {
    return std::isfinite(seconds) && seconds > 0.0F ? seconds : 0.0F;
}

};  // namespace

Fades::Fades() = default;

Fades::Fades(float duration, const boost::shared_ptr<const Curve>& easing) :
    duration_(held(duration)),
    easing_(easing) {
}

void Fades::set(const Pair& pair, float seconds) {
    pairs_[pair] = held(seconds);
}

float Fades::between(const Pair& pair) const {
    const auto found = pairs_.find(pair);
    return found == pairs_.end() ? duration_ : found->second;
}

const boost::shared_ptr<const Curve>& Fades::easing() const noexcept {
    return easing_;
}

};  // namespace v3d::animation
