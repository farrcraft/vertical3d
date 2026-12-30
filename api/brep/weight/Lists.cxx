/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lists.h"

#include <api/brep/Attributes.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <vector>

#include "Influence.h"

namespace v3d::brep::weight {

/**
 **/
Influences normalized(const Influences& influences) {
    float sum = 0.0F;
    for (const Influence& influence : influences) {
        sum += influence.weight;
    }
    Influences made;
    made.reserve(influences.size());
    for (const Influence& influence : influences) {
        if (const float weight = influence.weight / sum; weight > 0.0F) {
            made.push_back({ .group = influence.group, .weight = weight });
        }
    }
    return made;
}

/**
 **/
Influences largest(const Influences& influences, std::size_t count) {
    if (influences.size() <= count) {
        return influences;
    }
    Influences kept = influences;
    std::ranges::stable_sort(kept, std::ranges::greater{}, &Influence::weight);
    kept.resize(count);
    std::ranges::sort(kept, std::ranges::less{}, &Influence::group);
    return kept;
}

/**
 **/
Influences mixed(const std::vector<Influences>& held, const std::vector<Attributes::Weight>& from) {
    Influences shares;
    for (const Attributes::Weight& share : from) {
        for (const Influence& influence : held[share.part]) {
            shares.push_back({ .group = influence.group, .weight = influence.weight * share.weight });
        }
    }
    // the shares of one group stay in the order of from, so the sum is the same on every run
    std::ranges::stable_sort(shares, std::ranges::less{}, &Influence::group);
    Influences made;
    for (std::size_t entry = 0; entry < shares.size();) {
        Influence sum{ .group = shares[entry].group, .weight = 0.0F };
        for (; entry < shares.size() && shares[entry].group == sum.group; entry++) {
            sum.weight += shares[entry].weight;
        }
        if (sum.weight > 0.0F) {
            sum.weight = std::min(sum.weight, 1.0F);
            made.push_back(sum);
        }
    }
    return made;
}

};  // namespace v3d::brep::weight
