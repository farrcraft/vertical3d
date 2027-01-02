/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <vertical3d/src/scene/node/SolveNode.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <set>
#include <utility>
#include <vector>

#include "Active.h"
#include "Lookup.h"

namespace v3d::editor::scene::evaluation {

/**
 **/
Joints::Joints(const Lookup& lookup) :
    lookup_(lookup) {
}

/**
 **/
void Joints::take(const std::vector<const Active*>& constraints) {
    std::set<unsigned int> posed;
    for (const Active* const each : constraints) {
        posed.insert(each->posed.begin(), each->posed.end());
    }
    for (const Active* const each : constraints) {
        for (const std::vector<unsigned int>* const items : { &each->posed, &each->read }) {
            for (const unsigned int item : *items) {
                take(item, posed);
            }
        }
    }
}

/**
 **/
void Joints::take(unsigned int item, const std::set<unsigned int>& posed) {
    const std::vector<unsigned int> chain = lookup_.upFrom(item);
    const auto top = std::ranges::find_if(chain | std::views::reverse, [&posed](unsigned int each) { return posed.contains(each); });
    if (top == chain.rend()) {
        fixed_.insert(item);
        return;
    }
    // the base of a reverse iterator is the element after the one it is at
    moved_.insert(chain.begin(), top.base());
    if (top.base() != chain.end()) {
        fixed_.insert(*top.base());
    }
}

/**
 **/
void Joints::number(node::SolveNode::Group* group) {
    group->fixed.assign(fixed_.begin(), fixed_.end());
    for (const unsigned int each : fixed_) {
        places_.emplace(each, places_.size());
    }
    // what has fewer items above it comes first, so each is after what it is beneath
    std::vector<std::pair<std::size_t, unsigned int>> ordered;
    ordered.reserve(moved_.size());
    for (const unsigned int each : moved_) {
        ordered.emplace_back(lookup_.upFrom(each).size(), each);
    }
    std::ranges::sort(ordered);
    for (const unsigned int each : ordered | std::views::values) {
        const unsigned int parent = lookup_.parent(each);
        group->members.push_back({ .item = each, .above = parent == 0 ? std::nullopt : std::optional(places_.at(parent)) });
        places_.emplace(each, places_.size());
    }
}

/**
 **/
std::size_t Joints::count() const noexcept {
    return fixed_.size() + moved_.size();
}

/**
 **/
std::uint16_t Joints::at(unsigned int item) const {
    return static_cast<std::uint16_t>(places_.at(item));
}

};  // namespace v3d::editor::scene::evaluation
