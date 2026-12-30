/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/figure/Part.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>
#include <limits>

namespace v3d::moya::kernel::geometry::figure {

/**
 * The hit in front among those a ray meets on the parts of figures, as a traversal finds them in
 * any order. A traversal offers it each such hit, and keeps none of them as its own nearest, so
 * that no part hides another by its distance.
 *
 * A figure stands where the nearest of its hits that count lies, and the nearest figure is the one
 * kept. Its hit in front is the one drawn over every other of its hits that count.
 *
 * A surface that is no part of the figure hides the parts behind it. The traversal gives the
 * distance of the nearest one, when it has looked at every hit, to again(). A second look is
 * needed where the hit in front lies behind that surface, or where a hit of the figure was let go
 * while another figure was the nearest. The second look is at the figure's hits before the
 * surface alone, and there is never a third.
 **/
class Front {
 public:
    /** Whether a figure is in front of what the traversal found, once again() is false. **/
    MOYA_KERNEL bool found() const {
        return hit_.found();
    }

    /** The hit in front. **/
    MOYA_KERNEL const Hit & hit() const {
        return hit_;
    }

    /**
     * Offers a hit on a part. counts(hit) is whether it counts, as a traversal's filter decides. It
     * is asked only about a hit that would change what is kept.
     **/
    template <typename C>
    MOYA_KERNEL void offer(const Part & part, const Hit & hit, const C & counts) {
        const bool own = (found() || second_) && together(part, hit, part_, hit_);
        if (second_ && !own) {
            return;
        }
        if (found() && !own) {
            // figures at one distance are told apart by their numbers, not by which came first
            if (hit.distance > nearest_ || (hit.distance == nearest_ && part.figure <= part_.figure)) {
                dropped_ |= markOf(part, hit);
            } else if (counts(hit)) {
                dropped_ |= markOf(part_, hit_);
                keep(part, hit);
                nearest_ = hit.distance;
            }
            return;
        }
        const bool nearer = hit.distance < nearest_;
        const bool front = !found() || over(part, hit, part_, hit_);
        if ((!nearer && !front) || !counts(hit)) {
            return;
        }
        nearest_ = nearer ? hit.distance : nearest_;
        if (front) {
            keep(part, hit);
        }
    }

    /**
     * Whether the traversal has to look again, at hits nearer than met alone. met is the distance
     * of the nearest hit that is on no figure, or the ray's end where there is none.
     **/
    MOYA_KERNEL bool again(float met) {
        if (!found()) {
            return false;
        }
        if (!(nearest_ < met)) {
            hit_.primitive = kNoPrimitive;
            return false;
        }
        if (second_ || (hit_.distance < met && (dropped_ & markOf(part_, hit_)) == 0U)) {
            return false;
        }
        second_ = true;
        hit_.primitive = kNoPrimitive;
        nearest_ = std::numeric_limits<float>::infinity();
        return true;
    }

 private:
    MOYA_KERNEL void keep(const Part & part, const Hit & hit) {
        part_ = part;
        hit_ = hit;
    }

    /** One of 32 bits, the same for every hit of a figure. Two figures may share a bit. **/
    MOYA_KERNEL static std::uint32_t markOf(const Part & part, const Hit & hit) {
        // Fibonacci hashing: the golden ratio of 2^32, whose top five bits choose the bit
        constexpr std::uint32_t kGolden = 0x9e3779b9U;
        constexpr std::uint32_t kToBit = 27U;
        std::uint32_t value = static_cast<std::uint32_t>(part.figure) * kGolden;
        for (std::uint32_t level = 0; level < part.level && level < kInstanceDepth; ++level) {
            value = (value ^ hit.instances[level]) * kGolden;
        }
        return 1U << (value >> kToBit);
    }

    Hit hit_;
    Part part_;
    float nearest_ { std::numeric_limits<float>::infinity() };

    /** The marks of the figures whose hits were let go. **/
    std::uint32_t dropped_ { 0 };

    /** Whether this is the second look, which keeps to the figure the first found nearest. **/
    bool second_ { false };
};

};  // namespace v3d::moya::kernel::geometry::figure
