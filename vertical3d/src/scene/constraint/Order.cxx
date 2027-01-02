/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Order.h"

#include <api/animation/constraint/Order.h>
#include <api/animation/constraint/Solver.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <vector>

#include "Constraint.h"
#include "Joints.h"
#include "Kind.h"
#include "List.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
Order::Order(const Scene& scene) {
    const List list = scene.constraints();
    const std::vector<Constraint>& constraints = list.constraints();
    std::ranges::transform(constraints, std::back_inserter(suggested_), &Constraint::id);
    Joints joints(scene);
    std::vector<boost::shared_ptr<const v3d::animation::constraint::Solver>> solvers;
    for (const Constraint& each : constraints) {
        Kind::Joined joined;
        std::ranges::transform(each.items, std::back_inserter(joined.joints), [&joints](std::int64_t item) { return joints.of(item); });
        // one with no target follows the joint of no item, which nothing poses
        joined.target = joints.of(each.target);
        if (each.pole != 0) {
            joined.pole = joints.of(each.pole);
        }
        solvers.push_back(each.kind->solver(joined, each.numbers));
    }
    // the engine numbers a joint in 16 bits, and a list past that is left as it is
    if (joints.ids().size() > std::numeric_limits<std::uint16_t>::max()) {
        return;
    }
    const v3d::animation::constraint::Order order(joints.constrained(solvers));
    suggested_.clear();
    std::ranges::transform(order.suggested(), std::back_inserter(suggested_), [&constraints](std::size_t place) { return constraints[place].id; });
    for (const v3d::animation::constraint::Order::Late& each : order.late()) {
        late_.push_back({ .reader = constraints[each.reader].id, .writer = constraints[each.writer].id, .item = joints.ids()[each.joint] });
    }
}

/**
 **/
const std::vector<std::int64_t>& Order::suggested() const noexcept {
    return suggested_;
}

/**
 **/
const std::vector<Order::Late>& Order::late() const noexcept {
    return late_;
}

};  // namespace v3d::editor::scene::constraint
