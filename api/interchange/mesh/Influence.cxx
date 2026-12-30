/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Influence.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

namespace v3d::interchange::mesh {

void addInfluence(Influences* influences, const Influence& influence) {
    if (!std::isfinite(influence.weight) || influence.weight <= 0.0F) {
        return;
    }
    const auto at = std::ranges::lower_bound(*influences, influence.joint, {}, &Influence::joint);
    if (at != influences->end() && at->joint == influence.joint) {
        at->weight += influence.weight;
        return;
    }
    influences->insert(at, influence);
}

Influences largest(const Influences& influences, std::size_t count) {
    // the places of the influences kept, in the order they are listed in
    std::vector<std::size_t> places;
    for (std::size_t place = 0; place < influences.size(); place++) {
        if (influences[place].weight > 0.0F) {
            places.push_back(place);
        }
    }
    if (places.size() > count) {
        std::ranges::stable_sort(places, std::ranges::greater{}, [&influences](std::size_t place) { return influences[place].weight; });
        places.resize(count);
        std::ranges::sort(places);
    }
    float sum = 0.0F;
    for (const std::size_t place : places) {
        sum += influences[place].weight;
    }
    Influences kept;
    kept.reserve(places.size());
    for (const std::size_t place : places) {
        if (const float weight = influences[place].weight / sum; weight > 0.0F) {
            kept.push_back({ .joint = influences[place].joint, .weight = weight });
        }
    }
    return kept;
}

};  // namespace v3d::interchange::mesh
