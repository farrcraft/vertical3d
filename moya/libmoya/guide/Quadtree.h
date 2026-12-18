/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/guide/DirectionNode.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec4.hpp>

namespace v3d::moya::guide {

/**
 * A node of a quadtree over the square of directions, as the host holds it. Each quadrant has a
 * child, or kNoNode where it is a leaf, and the integer sum of the weights that fell in it.
 **/
struct QuadNode {
    std::array<std::uint32_t, 4> children { kernel::guide::kNoNode, kernel::guide::kNoNode, kernel::guide::kNoNode, kernel::guide::kNoNode };
    std::array<std::uint64_t, 4> sums {};
};

/**
 * A quadtree: its root first, and each node after its parent. Empty for a quadtree that has
 * learned nothing.
 **/
using Quadtree = std::vector<QuadNode>;

/** The deepest a quadtree's leaf lies: its root's quadrants are at depth one. **/
inline constexpr std::uint32_t kDeepest = 20;

/** The share of a quadtree's light above which a quadrant is divided. **/
inline constexpr double kDivided = 0.01;

/** The sum of a quadtree's weights: zero for one that is empty. **/
std::uint64_t total(const Quadtree & tree);

/**
 * The quadtree a training quadtree learned: its shape, with each leaf quadrant's sum taken from
 * sums, four to a node in the tree's order, and each inner quadrant's the sum of its child's.
 **/
Quadtree learned(const Quadtree & training, std::span<const std::uint64_t> sums);

/**
 * The training quadtree for the next iteration, shaped from what one learned, its sums zero. A
 * quadrant that holds more than kDivided of the light is divided, down to kDeepest. A leaf of the
 * learned tree that is divided shares its sum evenly among its quarters, which are divided by the
 * same rule. A quadrant that holds less is a leaf, so a divided quadrant that has lost its light
 * is merged. An empty tree divides as though its light were even: every quadrant down to the
 * first depth at which a quadrant holds less than kDivided.
 **/
Quadtree refined(const Quadtree & learnt);

/**
 * Appends a learned quadtree's nodes to a field's sampling nodes, each child's index past first.
 * A node's chances are each quadrant's sum over the node's, or zero for a node that learned
 * nothing.
 **/
void appendSampling(const Quadtree & learnt, std::vector<kernel::guide::DirectionNode> & nodes);

/**
 * Appends a training quadtree's nodes to a field's training nodes, each child's index past
 * first.
 **/
void appendTraining(const Quadtree & training, std::vector<glm::uvec4> & nodes);

};  // namespace v3d::moya::guide
