/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/brush/Keeping.h>
#include <api/brep/weight/Influence.h>

#include <cstddef>
#include <cstdint>

namespace v3d::brep::weight::brush::internal {

/**
 * One point's groups while it is painted, by what may change them.
 **/
class Point final {
 public:
    /**
     * A locked group keeps its weight, a painted one has its new weight, and any other gives way to
     * them.
     **/
    enum class Part : std::uint8_t { Locked, Painted, Other };

    /**
     * Add one of the point's groups. The point is not in one whose weight is 0.
     **/
    void add(const Influence& influence, Part part);

    /**
     * @param before the point's groups before it was painted
     * @return whether a weight is another than before
     **/
    bool changed(const Influences& before) const;

    /**
     * @param before the point's groups before it was painted
     * @return its groups once the others have given way, or those before when nothing can keep the
     *         point whole
     **/
    Influences kept(const Influences& before, const Keeping& keeping) const;

 private:
    static float sum(const Influences& influences);

    /**
     * Scale weights to sum to a number, or take them all out when it is nothing.
     **/
    static void share(Influences* influences, float total);

    /**
     * Keep the point to a number of groups. The painted groups it was in stay, those it enters take
     * what room there is, and the others the rest.
     **/
    void hold(const Influences& before, std::size_t limit);

    /**
     * Make the weights sum to one. The others give way first, and then the painted groups.
     * @return whether they could be, which they cannot when the point is in neither
     **/
    bool complete();

    /**
     * @return every group the point is in, in group order
     **/
    Influences all() const;

    Influences locked_;
    Influences painted_;
    Influences others_;
};

};  // namespace v3d::brep::weight::brush::internal
