/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Point.h"

#include <api/brep/weight/brush/Keeping.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Lists.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <vector>

namespace v3d::brep::weight::brush::internal {

/**
 **/
void Point::add(const Influence& influence, Part part) {
    if (!(influence.weight > 0.0F)) {
        return;
    }
    switch (part) {
        case Part::Locked:
            locked_.push_back(influence);
            break;
        case Part::Painted:
            painted_.push_back(influence);
            break;
        case Part::Other:
            others_.push_back(influence);
            break;
    }
}

/**
 **/
bool Point::changed(const Influences& before) const {
    return all() != before;
}

/**
 **/
Influences Point::kept(const Influences& before, const Keeping& keeping) const {
    Point made = *this;
    if (keeping.limit) {
        made.hold(before, *keeping.limit);
    }
    if (keeping.whole && !made.complete()) {
        return before;
    }
    return made.all();
}

/**
 **/
float Point::sum(const Influences& influences) {
    float total = 0.0F;
    for (const Influence& influence : influences) {
        total += influence.weight;
    }
    return total;
}

/**
 **/
void Point::share(Influences* influences, float total) {
    const float held = sum(*influences);
    for (Influence& influence : *influences) {
        influence.weight = total > WHOLE_TOLERANCE && held > 0.0F ? std::min(influence.weight / held * total, 1.0F) : 0.0F;
    }
    std::erase_if(*influences, [](const Influence& influence) { return !(influence.weight > 0.0F); });
}

/**
 **/
void Point::hold(const Influences& before, std::size_t limit) {
    const auto entered = [&before](const Influence& influence) {
        return std::ranges::find(before, influence.group, &Influence::group) == before.end();
    };
    Influences entering;
    std::ranges::copy_if(painted_, std::back_inserter(entering), entered);
    std::erase_if(painted_, entered);
    const std::size_t staying = locked_.size() + painted_.size();
    entering = largest(entering, limit - std::min(limit, staying));
    painted_.insert(painted_.end(), entering.begin(), entering.end());
    const std::size_t taken = locked_.size() + painted_.size();
    others_ = largest(others_, limit - std::min(limit, taken));
}

/**
 **/
bool Point::complete() {
    const float left = std::max(1.0F - sum(locked_), 0.0F);
    const float painted = sum(painted_);
    if (others_.empty() && painted_.empty()) {
        return left <= WHOLE_TOLERANCE;
    }
    if (others_.empty() || painted > left) {
        others_.clear();
        share(&painted_, left);
    } else {
        share(&others_, left - painted);
    }
    return true;
}

/**
 **/
Influences Point::all() const {
    Influences whole = locked_;
    whole.insert(whole.end(), painted_.begin(), painted_.end());
    whole.insert(whole.end(), others_.begin(), others_.end());
    std::ranges::sort(whole, std::ranges::less{}, &Influence::group);
    return whole;
}

};  // namespace v3d::brep::weight::brush::internal
