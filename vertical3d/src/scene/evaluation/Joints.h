/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/node/SolveNode.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "Active.h"
#include "Lookup.h"

namespace v3d::editor::scene::evaluation {

/**
 * The joints of a group: the items constraints move with what stands between them, and those that
 * stay where they are.
 **/
class Joints final {
 public:
    /**
     * @param lookup finds the items, and has to outlive this
     **/
    explicit Joints(const Lookup& lookup);

    /**
     * Take the items of a group's constraints.
     **/
    void take(const std::vector<const Active*>& constraints);

    /**
     * Number the joints, and list them in a group.
     **/
    void number(node::SolveNode::Group* group);

    /**
     * @return how many joints there are
     **/
    std::size_t count() const noexcept;

    /**
     * @return the number of an item's joint, once they are numbered
     **/
    std::uint16_t at(unsigned int item) const;

 private:
    /**
     * Take one item, with what is above it up to the topmost item that a constraint poses.
     **/
    void take(unsigned int item, const std::set<unsigned int>& posed);

    const Lookup& lookup_;
    std::set<unsigned int> fixed_;
    std::set<unsigned int> moved_;
    std::map<unsigned int, std::size_t> places_;
};

};  // namespace v3d::editor::scene::evaluation
