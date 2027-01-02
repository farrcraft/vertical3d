/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Groups.h"

#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/node/SolveNode.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <ranges>
#include <utility>
#include <vector>

#include "Active.h"
#include "Joints.h"
#include "Lookup.h"

namespace v3d::editor::scene::evaluation {

namespace {

using Group = node::SolveNode::Group;

/**
 * Find the items of each constraint that is on, leaving out those that lack one.
 **/
std::vector<Active> activeOf(const constraint::List& list, const Lookup& lookup) {
    std::vector<Active> found;
    for (const constraint::Constraint& each : list.constraints()) {
        if (!each.on) {
            continue;
        }
        Active active{ .constraint = &each };
        std::ranges::transform(each.items, std::back_inserter(active.posed), lookup.item);
        active.read.push_back(lookup.item(each.target));
        if (each.pole != 0) {
            active.read.push_back(lookup.item(each.pole));
        }
        if (!std::ranges::contains(active.posed, 0U) && !std::ranges::contains(active.read, 0U)) {
            found.push_back(std::move(active));
        }
    }
    return found;
}

/**
 * The constraints that pose an item that one constraint poses or reads, or one above such an item.
 * @param posing the constraints that pose each item
 **/
std::vector<std::size_t> reached(const Active& active, const std::map<unsigned int, std::vector<std::size_t>>& posing, const Lookup& lookup) {
    std::vector<std::size_t> found;
    for (const std::vector<unsigned int>* const items : { &active.posed, &active.read }) {
        for (const unsigned int item : *items) {
            for (const unsigned int at : lookup.upFrom(item)) {
                if (const auto there = posing.find(at); there != posing.end()) {
                    found.insert(found.end(), there->second.begin(), there->second.end());
                }
            }
        }
    }
    return found;
}

/**
 * Sort constraints into those that are solved together, each set in the order of the list.
 **/
std::vector<std::vector<std::size_t>> joined(const std::vector<Active>& active, const Lookup& lookup) {
    // the constraints that pose each item, and for each constraint an earlier one of its group
    std::map<unsigned int, std::vector<std::size_t>> posing;
    for (std::size_t each = 0; each < active.size(); each++) {
        for (const unsigned int item : active[each].posed) {
            posing[item].push_back(each);
        }
    }
    std::vector<std::size_t> before(active.size());
    std::iota(before.begin(), before.end(), std::size_t{ 0 });
    const auto first = [&before](std::size_t each) {
        while (before[each] != each) {
            each = before[each];
        }
        return each;
    };
    for (std::size_t each = 0; each < active.size(); each++) {
        for (const std::size_t other : reached(active[each], posing, lookup)) {
            const auto [low, high] = std::minmax({ first(each), first(other) });
            before[high] = low;
        }
    }
    std::map<std::size_t, std::vector<std::size_t>> sets;
    for (std::size_t each = 0; each < active.size(); each++) {
        sets[first(each)].push_back(each);
    }
    std::vector<std::vector<std::size_t>> made;
    std::ranges::move(sets | std::views::values, std::back_inserter(made));
    return made;
}

/**
 * One constraint by the numbers of its joints.
 **/
node::SolveNode::Bound boundOf(const Active& active, const Joints& joints, std::size_t fixed, const Lookup& lookup) {
    const constraint::Constraint& constraint = *active.constraint;
    node::SolveNode::Bound bound{ .kind = constraint.kind, .holder = joints.at(active.posed.front()) - fixed };
    for (const unsigned int each : active.posed) {
        bound.joined.joints.push_back(joints.at(each));
    }
    bound.joined.target = joints.at(active.read.front());
    if (active.read.size() > 1) {
        bound.joined.pole = joints.at(active.read.back());
    }
    if (constraint.kind->chains()) {
        bound.joined.tip = lookup.tip(active.posed.back());
    }
    for (const constraint::Kind::Setting& setting : constraint.kind->settings()) {
        bound.paths.emplace(setting.name, constraint::List::path(constraint.id, setting.name));
    }
    return bound;
}

};  // namespace

/**
 **/
Groups groupsOf(const constraint::List& list, const Lookup& lookup) {
    Groups groups;
    const std::vector<Active> active = activeOf(list, lookup);
    for (const std::vector<std::size_t>& each : joined(active, lookup)) {
        std::vector<const Active*> constraints;
        constraints.reserve(each.size());
        for (const std::size_t place : each) {
            constraints.push_back(&active[place]);
        }
        Joints joints(lookup);
        joints.take(constraints);
        // the engine numbers a joint in 16 bits, and a group past that is not solved
        if (joints.count() > std::numeric_limits<std::uint16_t>::max()) {
            continue;
        }
        Group group;
        joints.number(&group);
        for (const Active* const constraint : constraints) {
            group.constraints.push_back(boundOf(*constraint, joints, group.fixed.size(), lookup));
        }
        groups.emplace(constraints.front()->posed.front(), std::move(group));
    }
    return groups;
}

/**
 **/
std::map<unsigned int, unsigned int> posedBy(const Groups& groups) {
    std::map<unsigned int, unsigned int> found;
    for (const auto& [name, group] : groups) {
        for (const node::SolveNode::Bound& bound : group.constraints) {
            for (const std::uint16_t joint : bound.joined.joints) {
                found.emplace(group.members[joint - group.fixed.size()].item, name);
            }
        }
    }
    return found;
}

};  // namespace v3d::editor::scene::evaluation
