/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/bench/boxes/Hierarchy.h>

#include <moya/bench/boxes/Triangles.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/kernel/geometry/primitive/Shapes.h>
#include <moya/libmoya/kernel/geometry/Ray.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::bench::boxes {

namespace {

namespace cpu = device::cpu;

/** The most triangles a leaf holds. **/
constexpr std::size_t kLeafTriangles = 4;

/** A node of eight empty children. **/
cpu::Node emptied() {
    cpu::Node out;
    constexpr float kFar = std::numeric_limits<float>::infinity();
    for (std::uint32_t slot = 0; slot < cpu::kWidth; ++slot) {
        out.lowerX[slot] = out.lowerY[slot] = out.lowerZ[slot] = kFar;
        out.upperX[slot] = out.upperY[slot] = out.upperZ[slot] = -kFar;
        out.child[slot] = cpu::kEmpty;
        out.count[slot] = 0;
    }
    return out;
}

/** Grows a child's box to hold points. **/
void bound(cpu::Node & node, std::uint32_t slot, std::span<const glm::vec3> points) {
    for (const glm::vec3 & point : points) {
        node.lowerX[slot] = std::min(node.lowerX[slot], point.x);
        node.lowerY[slot] = std::min(node.lowerY[slot], point.y);
        node.lowerZ[slot] = std::min(node.lowerZ[slot], point.z);
        node.upperX[slot] = std::max(node.upperX[slot], point.x);
        node.upperY[slot] = std::max(node.upperY[slot], point.y);
        node.upperZ[slot] = std::max(node.upperZ[slot], point.z);
    }
}

};  // namespace

Hierarchy::Hierarchy(const Triangles & scene) : points_(scene.points), references_(scene.points.size() / 3U) {
    std::iota(references_.begin(), references_.end(), 0U);
    const std::uint32_t root = build(0, references_.size());
    // the world's one leaf holds the instance, whose reference follows the triangles'
    const auto placed = static_cast<std::uint32_t>(references_.size());
    references_.push_back(0U);
    cpu::Node world = emptied();
    bound(world, 0, std::span(points_));
    world.child[0] = cpu::kLeaf | placed;
    world.count[0] = 1;
    world_ = static_cast<std::uint32_t>(nodes_.size());
    nodes_.push_back(world);
    instance_.root = root;
    instance_.geometry = 0;
    instance_.visibility = kernel::geometry::kEveryRay;
    held_.form = kernel::geometry::primitive::Form::Triangles;
    held_.points.count = static_cast<std::uint32_t>(points_.size());
}

cpu::Traversal Hierarchy::traversal() {
    cpu::Traversal out;
    out.nodes = { nodes_.data(), static_cast<std::uint32_t>(nodes_.size()) };
    out.references = { references_.data(), static_cast<std::uint32_t>(references_.size()) };
    out.primitives.points = { points_.data(), static_cast<std::uint32_t>(points_.size()) };
    out.primitives.times = { &time_, 1U };
    out.primitives.geometries = { &held_, 1U };
    out.instances = { &instance_, 1U };
    out.world = world_;
    return out;
}

std::span<const glm::vec3> Hierarchy::corners(std::size_t reference) const {
    return std::span(points_).subspan(static_cast<std::size_t>(references_[reference]) * 3U, 3U);
}

std::size_t Hierarchy::halve(std::size_t begin, std::size_t end) {
    const auto centre = [this](std::uint32_t triangle) {
        const glm::vec3 * at = &points_[static_cast<std::size_t>(triangle) * 3U];
        return at[0] + at[1] + at[2];
    };
    glm::vec3 low { std::numeric_limits<float>::infinity() };
    glm::vec3 high { -std::numeric_limits<float>::infinity() };
    for (std::size_t at = begin; at < end; ++at) {
        low = glm::min(low, centre(references_[at]));
        high = glm::max(high, centre(references_[at]));
    }
    const glm::vec3 extent = high - low;
    int widest = extent.y > extent.x ? 1 : 0;
    if (extent.z > extent[widest]) {
        widest = 2;
    }
    const std::size_t middle = begin + ((end - begin) / 2U);
    const auto first = references_.begin();
    std::nth_element(first + static_cast<std::ptrdiff_t>(begin), first + static_cast<std::ptrdiff_t>(middle), first + static_cast<std::ptrdiff_t>(end),
        [&](std::uint32_t left, std::uint32_t right) {
            const float before = centre(left)[widest];
            const float after = centre(right)[widest];
            // the index settles a tie, so every standard library builds the same hierarchy
            return before < after || (before == after && left < right);
        });
    return middle;
}

std::uint32_t Hierarchy::build(std::size_t begin, std::size_t end) {
    // three rounds of halving, each run splitting while it holds more than a leaf may
    std::vector<std::size_t> cuts { begin, end };
    for (int round = 0; round < 3; ++round) {
        std::vector<std::size_t> finer { begin };
        for (std::size_t run = 1; run < cuts.size(); ++run) {
            if (cuts[run] - cuts[run - 1] > kLeafTriangles) {
                finer.push_back(halve(cuts[run - 1], cuts[run]));
            }
            finer.push_back(cuts[run]);
        }
        cuts = std::move(finer);
    }
    const auto index = static_cast<std::uint32_t>(nodes_.size());
    nodes_.push_back(emptied());
    for (std::uint32_t slot = 0; slot + 1U < cuts.size(); ++slot) {
        const std::size_t from = cuts[slot];
        const std::size_t to = cuts[slot + 1U];
        for (std::size_t at = from; at < to; ++at) {
            bound(nodes_[index], slot, corners(at));
        }
        const bool leaf = to - from <= kLeafTriangles;
        // built before it is stored, because building a child moves the nodes
        const std::uint32_t child = leaf ? cpu::kLeaf | static_cast<std::uint32_t>(from) : build(from, to);
        nodes_[index].child[slot] = child;
        nodes_[index].count[slot] = leaf ? static_cast<std::uint32_t>(to - from) : 0U;
    }
    return index;
}

};  // namespace v3d::moya::bench::boxes
