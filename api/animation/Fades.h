/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Curve.h"

#include <compare>
#include <cstdint>
#include <map>

#include <boost/shared_ptr.hpp>

namespace v3d::animation {

/**
 * How long a mixer takes to change from one clip to another: a default, and a time of its own for
 * each pair of clips that needs one. Many mixers can share one.
 **/
class Fades final {
 public:
    /**
     * A change from one clip to another, each an index into the model's clips. Mixer::none is the
     * empty entry, so a fade to or from the rest pose can have a time of its own.
     **/
    struct Pair final {
        uint32_t from = 0;
        uint32_t to = 0;

        auto operator<=>(const Pair& other) const = default;
    };

    /**
     * Every change is a cut, until it is given a time.
     **/
    Fades();

    /**
     * @param duration the seconds a pair with no time of its own takes. One that is negative or
     *        not finite is 0, which is a cut
     * @param easing the curve a fade follows, as Mixer::Start::easing describes, or null for a
     *        straight line
     **/
    explicit Fades(float duration, const boost::shared_ptr<const Curve>& easing = nullptr);

    /**
     * Give a pair of clips a time in seconds. One that is negative or not finite is 0. The pair is
     * ordered, so the change back keeps its own time.
     **/
    void set(const Pair& pair, float seconds);

    /**
     * @return the seconds a pair takes: its own time, or the default
     **/
    float between(const Pair& pair) const;

    const boost::shared_ptr<const Curve>& easing() const noexcept;

 private:
    float duration_ = 0.0F;
    boost::shared_ptr<const Curve> easing_;
    std::map<Pair, float> pairs_;
};

};  // namespace v3d::animation
