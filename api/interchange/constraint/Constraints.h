/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Solver.h>

#include <cstddef>
#include <vector>

#include <boost/shared_ptr.hpp>

/**
 * The constraints of a scene's nodes, in the form the engine solves them.
 **/
namespace v3d::interchange::constraint {

/**
 * What poses the nodes of a scene after its keys have, such as a leg that reaches for a target.
 *
 * Each is one of the engine's own solvers, which numbers joints. A joint here is a node of the
 * scene, which need not be one of a skin's. A joint's own space is its node's, and Space::Local is
 * the space of the node's parent. Space::World is the scene's. The lengths of a constraint are in
 * metres.
 *
 * A slider's clip numbers the same joints. It holds the keys that the scene's clip of the same name
 * has of them, or those of the scene's own timeline when it has no name. The constraints of a
 * cut-out figure are its rig's, and none of these.
 **/
struct Constraints final {
    std::vector<std::size_t> joints{};  /**< the node of each joint a constraint numbers, each node once **/

    /**
     * What poses the nodes, in the order they solve. None is null.
     **/
    std::vector<boost::shared_ptr<const v3d::animation::constraint::Solver>> solvers{};
};

};  // namespace v3d::interchange::constraint
