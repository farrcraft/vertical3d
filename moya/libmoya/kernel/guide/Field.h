/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/Atomic.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/guide/DirectionNode.h>
#include <moya/libmoya/kernel/guide/SpaceNode.h>
#include <moya/libmoya/kernel/guide/Square.h>
#include <moya/libmoya/kernel/guide/Weight.h>
#include <moya/libmoya/kernel/sample/Pick.h>

#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::kernel::guide {

/**
 * The chance that a guided sample takes its direction from the guiding field, rather than from the
 * lobe or the phase function it mixes the field with.
 **/
inline constexpr float kFieldShare = 0.5F;

/**
 * The SD-tree that guides directions, as kernel code reads it: a binary tree over a cube of
 * space, whose leaves each hold a quadtree over the square that squareOf() maps directions to.
 * The host builds it, and rebuilds it between iterations from what kernel code added to it.
 *
 * - lower and side are the cube the root holds.
 * - space is the tree over space, its root first.
 * - sampling is the nodes of every leaf's sampling quadtree.
 * - training is the children of every node of every leaf's training quadtree, as a
 *   DirectionNode holds them.
 * - sums holds four integers for each node of training, one for each quadrant, which training
 *   samples that fall in the quadrant add their weight to. Only a leaf quadrant's is added to.
 * - counts holds, for each node of space, the training samples a leaf took.
 *
 * A frozen field takes no more training samples: training, sums and counts are empty, and the
 * field is drawn from alone.
 **/
struct Field {
    glm::vec3 lower { 0.0F };
    float side { 0.0F };
    Array<SpaceNode> space;
    Array<DirectionNode> sampling;
    Array<glm::uvec4> training;
    Array<std::uint64_t> sums;
    Array<std::uint64_t> counts;

    /** The leaf of space a point is in. A point outside the cube is in the leaf nearest it. **/
    MOYA_KERNEL std::uint32_t leafAt(const glm::vec3 & point) const {
        glm::vec3 below = lower;
        glm::vec3 extent { side };
        std::uint32_t at = 0U;
        while (!space[at].leaf()) {
            const SpaceNode & node = space[at];
            const auto axis = static_cast<glm::vec3::length_type>(node.axis);
            extent[axis] *= 0.5F;
            const float middle = below[axis] + extent[axis];
            if (point[axis] < middle) {
                at = node.left;
            } else {
                below[axis] = middle;
                at = node.left + 1U;
            }
        }
        return at;
    }

    /** Whether the field guides a render: false when its tree over space is empty. **/
    MOYA_KERNEL bool guiding() const {
        return space.size != 0U;
    }

    /** Whether paths train the field: false for a frozen field, and for a render not guided. **/
    MOYA_KERNEL bool trains() const {
        return counts.size != 0U;
    }

    /** Whether a leaf has learned light to draw directions from. **/
    MOYA_KERNEL bool guides(std::uint32_t leaf) const {
        return space[leaf].sampling != kNoNode;
    }

    /**
     * A direction drawn from a leaf's sampling quadtree with two random numbers, and its density
     * over solid angle. Each node draws its column by the first number and the quadrant within
     * the column by the second, each stretched over what it chose, and a leaf quadrant's square is
     * drawn evenly. The leaf guides().
     **/
    MOYA_KERNEL glm::vec3 sample(std::uint32_t leaf, glm::vec2 u, float & density) const {
        glm::vec2 origin { 0.0F };
        float size = 1.0F;
        float squareDensity = 1.0F;
        std::uint32_t at = space[leaf].sampling;
        while (true) {
            const DirectionNode & node = sampling[at];
            const float lowerColumn = columnShare(node, 0U);
            const std::uint32_t column = u.x < lowerColumn ? 0U : 1U;
            const float columnChance = column == 0U ? lowerColumn : columnShare(node, 1U);
            u.x = sample::Pick::stretch(u.x, column == 0U ? 0.0F : lowerColumn, columnChance);
            const float lowerRow = rowShare(node, column, 0U);
            const std::uint32_t row = u.y < lowerRow ? 0U : 1U;
            const float rowChance = row == 0U ? lowerRow : rowShare(node, column, 1U);
            u.y = sample::Pick::stretch(u.y, row == 0U ? 0.0F : lowerRow, rowChance);
            squareDensity *= kQuarters * columnChance * rowChance;
            size *= 0.5F;
            origin += size * glm::vec2 { static_cast<float>(column), static_cast<float>(row) };
            const std::uint32_t child = node.children[static_cast<glm::uvec4::length_type>(column + (2U * row))];
            if (child == kNoNode) {
                break;
            }
            at = child;
        }
        density = squareDensity / kSphere;
        return directionOf(origin + (size * u));
    }

    /**
     * The density over solid angle with which sample() draws a direction from a leaf: zero where
     * the leaf does not guide.
     **/
    MOYA_KERNEL float density(std::uint32_t leaf, const glm::vec3 & direction) const {
        std::uint32_t at = space[leaf].sampling;
        if (at == kNoNode) {
            return 0.0F;
        }
        glm::vec2 square = squareOf(direction);
        float squareDensity = 1.0F;
        while (at != kNoNode) {
            const DirectionNode & node = sampling[at];
            const std::uint32_t quadrant = quadrantOf(square);
            const std::uint32_t column = quadrant % 2U;
            squareDensity *= kQuarters * columnShare(node, column) * rowShare(node, column, quadrant / 2U);
            at = node.children[static_cast<glm::uvec4::length_type>(quadrant)];
        }
        return squareDensity / kSphere;
    }

    /**
     * Adds a training sample to a leaf: one to its count, and its weight to the leaf quadrant of
     * its training quadtree that the direction falls in. Many threads add at once.
     **/
    MOYA_KERNEL void train(std::uint32_t leaf, const glm::vec3 & direction, float weight) const {
        addAtomic(counts[leaf], 1U);
        const std::uint64_t added = fixedWeight(weight);
        if (added == 0U) {
            return;
        }
        glm::vec2 square = squareOf(direction);
        std::uint32_t at = space[leaf].training;
        while (true) {
            const std::uint32_t quadrant = quadrantOf(square);
            const std::uint32_t child = training[at][static_cast<glm::uvec4::length_type>(quadrant)];
            if (child == kNoNode) {
                addAtomic(sums[(4U * at) + quadrant], added);
                return;
            }
            at = child;
        }
    }
};

};  // namespace v3d::moya::kernel::guide
