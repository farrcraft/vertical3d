/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/guide/Quadtree.h>
#include <moya/libmoya/kernel/guide/DirectionNode.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/guide/SpaceNode.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::guide {

/**
 * A guiding field: an SD-tree, a binary tree over a cube of space whose leaves each hold two
 * quadtrees over directions. Kernel code draws directions from each leaf's sampling quadtree, and
 * adds training samples to its training quadtree, through view(). Between iterations, update()
 * makes what the training quadtrees learned the sampling quadtrees, splits the leaves that took
 * many samples, and shapes new training quadtrees.
 *
 * The field holds the arrays view() points at. A device that keeps its own copies uploads them
 * after each update, and copies the sums and counts back before the next.
 *
 * A field is the same, byte for byte, after the same training samples, whatever order they came
 * in: its sums are integers, and update() reads nothing else.
 *
 * A frozen field takes no more training samples, and is not updated. words() gives the whole
 * field, what it has taken since its last update included, and read() gives it back.
 **/
class Field {
 public:
    /**
     * The training samples a leaf takes above which it splits, times the square root of the
     * samples a pixel of the iteration drew.
     **/
    static constexpr double kSplitCount = 12000.0;

    /**
     * A field over a box, which learns nothing yet: one leaf, which does not guide, and whose
     * training quadtree divides directions evenly. The field's cube has the box's centre, and its
     * side is the box's longest, or one for a box of no size.
     **/
    Field(const glm::vec3 & lower, const glm::vec3 & upper);

    /** The field as kernel code reads it, over the arrays this field holds. **/
    kernel::guide::Field view();

    /**
     * Learns from the training samples that kernel code added since the last update. samples is
     * the samples a pixel of the iteration that ended drew.
     *
     * Each leaf's training quadtree, with the sums it took, becomes its sampling quadtree. A leaf
     * that took more than kSplitCount times the square root of samples splits in half across its
     * axis. Each half keeps a copy of its quadtree and half its count, and splits again by the
     * same rule. Each leaf then has a training quadtree refined from its sampling quadtree, with
     * every sum and count zero.
     **/
    void update(std::uint32_t samples);

    /**
     * Stops the field training: it drops its training quadtrees and what they took, and view()
     * gives a field that trains() false. A frozen field stays frozen.
     **/
    void freeze();

    /** Whether the field is frozen. **/
    bool frozen() const {
        return frozen_;
    }

    /** What kernel code has added to the field since its last update: its sums and counts. **/
    struct Taken {
        std::vector<std::uint64_t> sums;
        std::vector<std::uint64_t> counts;
    };

    /** What the field has taken since its last update. **/
    Taken taken() const;

    /**
     * Puts back what the field had taken at an earlier point of the same iteration, as taken()
     * gave it, dropping the samples added since.
     **/
    void restore(const Taken & taken);

    /**
     * The whole field as 32-bit words, in the order read() reads. They hold its cube, whether it
     * is frozen, each node of its tree over space with its quadtrees, and what it has taken since
     * its last update.
     **/
    std::vector<std::uint32_t> words() const;

    /** The field words() gave, or none for words that do not hold one. **/
    static std::optional<Field> read(std::span<const std::uint32_t> words);

 private:
    Field() = default;

    /**
     * A node of the tree over space as the host holds it, with its leaf's two quadtrees. axis is
     * the one it splits across: x at the root, and each half the axis after its parent's.
     **/
    struct Region {
        std::uint32_t left { kernel::guide::kNoNode };
        std::uint32_t axis { 0 };
        std::uint64_t count { 0 };
        Quadtree sampling;
        Quadtree training;
        std::uint32_t trainingAt { 0 };
    };

    /**
     * Rebuilds the arrays view() points at from the regions, with every sum and count zero. A
     * frozen field has no training arrays.
     **/
    void flatten();

    glm::vec3 lower_ { 0.0F };
    float side_ { 1.0F };
    std::vector<Region> regions_;
    std::vector<kernel::guide::SpaceNode> space_;
    std::vector<kernel::guide::DirectionNode> sampling_;
    std::vector<glm::uvec4> training_;
    std::vector<std::uint64_t> sums_;
    std::vector<std::uint64_t> counts_;
    bool frozen_ { false };
};

};  // namespace v3d::moya::guide
