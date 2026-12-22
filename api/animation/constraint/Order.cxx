/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Order.h"

#include <api/animation/Skeleton.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/constraint/Solver.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "Constraint.h"
#include "Solver.h"

namespace v3d::animation::constraint {

namespace {

/**
 * Whether a joint stands above another, however many joints lie between them.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - named for where each stands
bool isAbove(std::uint16_t upper, std::uint16_t lower, const std::vector<std::int32_t>& parents) {
    std::size_t joint = lower;
    // a parent's index is lower than its child's, so the climb ends
    while (joint < parents.size() && parents[joint] >= 0 && static_cast<std::size_t>(parents[joint]) < joint) {
        joint = static_cast<std::size_t>(parents[joint]);
        if (joint == upper) {
            return true;
        }
    }
    return false;
}

/**
 * The first joint a writer poses that a reader reads, or none.
 **/
std::optional<std::uint16_t> readFrom(const Constraint& reader, const Constraint& writer, const std::vector<std::int32_t>& parents) {
    const auto poses = [&](std::uint16_t joint) { return std::ranges::contains(reader.writes, joint); };
    for (const std::uint16_t read : reader.reads) {
        for (const std::uint16_t written : writer.writes) {
            if (!poses(read) && (written == read || isAbove(written, read, parents))) {
                return written;
            }
        }
    }
    if (std::ranges::any_of(writer.writes, poses)) {
        return std::nullopt;
    }
    for (const std::uint16_t posed : reader.writes) {
        for (const std::uint16_t written : writer.writes) {
            if (isAbove(written, posed, parents)) {
                return written;
            }
        }
    }
    return std::nullopt;
}

template <typename Joint>
std::vector<std::int32_t> parentsOf(const std::vector<Joint>& joints) {
    std::vector<std::int32_t> parents;
    parents.reserve(joints.size());
    for (const Joint& joint : joints) {
        parents.push_back(joint.parent);
    }
    return parents;
}

template <typename Kind>
std::vector<Constraint> constraintsOf(const std::vector<boost::shared_ptr<const Kind>>& solvers) {
    std::vector<Constraint> constraints;
    constraints.reserve(solvers.size());
    for (const boost::shared_ptr<const Kind>& solver : solvers) {
        constraints.push_back(solver->constraint());
    }
    return constraints;
}

};  // namespace

Order::Order(const Skeleton& skeleton) {
    relate(constraintsOf<Solver>(skeleton.constraints), parentsOf(skeleton.joints));
}

Order::Order(const rig::Rig& rig) {
    relate(constraintsOf<rig::constraint::Solver>(rig.constraints), parentsOf(rig.joints));
}

void Order::relate(const std::vector<Constraint>& constraints, const std::vector<std::int32_t>& parents) {
    reads_.assign(constraints.size(), std::vector<std::optional<std::uint16_t>>(constraints.size()));
    for (std::size_t reader = 0; reader < constraints.size(); reader++) {
        for (std::size_t writer = 0; writer < constraints.size(); writer++) {
            if (reader != writer) {
                reads_[reader][writer] = readFrom(constraints[reader], constraints[writer], parents);
            }
        }
    }
}

std::vector<std::vector<bool>> Order::waiting(const std::vector<std::size_t>& left) const {
    std::vector<std::vector<bool>> waits(reads_.size(), std::vector<bool>(reads_.size(), false));
    for (const std::size_t reader : left) {
        for (const std::size_t writer : left) {
            waits[reader][writer] = reads_[reader][writer].has_value();
        }
    }
    for (const std::size_t between : left) {
        for (const std::size_t reader : left) {
            for (const std::size_t writer : left) {
                waits[reader][writer] = waits[reader][writer] || (waits[reader][between] && waits[between][writer]);
            }
        }
    }
    return waits;
}

std::vector<std::size_t> Order::suggested() const {
    std::vector<std::size_t> order;
    std::vector<std::size_t> left(reads_.size());
    for (std::size_t index = 0; index < left.size(); index++) {
        left[index] = index;
    }
    while (!left.empty()) {
        const std::vector<std::vector<bool>> waits = waiting(left);
        // the first that waits for nothing, or only for those in a loop with it. There always is
        // one, as a chain of waits ends at such a constraint or loop
        const auto next = std::ranges::find_if(left, [&](std::size_t reader) {
            return std::ranges::all_of(left, [&](std::size_t writer) { return !waits[reader][writer] || waits[writer][reader]; });
        });
        order.push_back(*next);
        left.erase(next);
    }
    return order;
}

std::vector<Order::Late> Order::late() const {
    std::vector<Late> found;
    for (std::size_t reader = 0; reader < reads_.size(); reader++) {
        for (std::size_t writer = reader + 1; writer < reads_.size(); writer++) {
            const std::optional<std::uint16_t>& joint = reads_[reader][writer];
            if (joint) {
                found.push_back({ .reader = reader, .writer = writer, .joint = *joint });
            }
        }
    }
    return found;
}

};  // namespace v3d::animation::constraint
