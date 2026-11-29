/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/accel/Builder.h>

#include <moya/libmoya/accel/Box.h>
#include <moya/libmoya/device/cpu/MotionNode.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/accel/Hierarchy.h>
#include <moya/libmoya/accel/MovingHierarchy.h>
#include <moya/libmoya/accel/Options.h>
#include <moya/libmoya/accel/internal/BinaryBuilder.h>
#include <moya/libmoya/accel/internal/BinaryNode.h>
#include <moya/libmoya/accel/internal/MovingBinaryNode.h>
#include <moya/libmoya/accel/internal/MovingReference.h>
#include <moya/libmoya/accel/internal/Reference.h>
#include <moya/libmoya/accel/internal/TemporalBuilder.h>
#include <moya/libmoya/accel/Sweep.h>
#include <moya/libmoya/device/CpuDevice.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace v3d::moya::accel {

namespace {

/** A node whose every slot is empty. **/
device::cpu::Node emptyNode() {
    device::cpu::Node node {};
    for (std::uint32_t slot = 0; slot < device::cpu::kWidth; ++slot) {
        node.lowerX[slot] = node.lowerY[slot] = node.lowerZ[slot] = std::numeric_limits<float>::infinity();
        node.upperX[slot] = node.upperY[slot] = node.upperZ[slot] = -std::numeric_limits<float>::infinity();
        node.child[slot] = device::cpu::kEmpty;
        node.count[slot] = 0;
    }
    return node;
}

void setBox(device::cpu::Node & node, std::uint32_t slot, const Box & box) {
    node.lowerX[slot] = box.lower.x;
    node.lowerY[slot] = box.lower.y;
    node.lowerZ[slot] = box.lower.z;
    node.upperX[slot] = box.upper.x;
    node.upperY[slot] = box.upper.y;
    node.upperZ[slot] = box.upper.z;
}

Box boxOf(const device::cpu::Node & node, std::uint32_t slot) {
    return Box { .lower = { node.lowerX[slot], node.lowerY[slot], node.lowerZ[slot] },
        .upper = { node.upperX[slot], node.upperY[slot], node.upperZ[slot] } };
}

/** A node's cost and its children's, over the root's area. **/
double nodeCost(const Hierarchy & hierarchy, std::uint32_t at, const Box & box, double rootArea) {
    double total = static_cast<double>(box.area()) / rootArea;
    const device::cpu::Node & node = hierarchy.nodes[at];
    for (std::uint32_t slot = 0; slot < device::cpu::kWidth; ++slot) {
        const std::uint32_t child = node.child[slot];
        if (child == device::cpu::kEmpty) {
            continue;
        }
        const Box childBox = boxOf(node, slot);
        if ((child & device::cpu::kLeaf) != 0) {
            total += (static_cast<double>(childBox.area()) / rootArea) * static_cast<double>(node.count[slot]);
        } else {
            total += nodeCost(hierarchy, child, childBox, rootArea);
        }
    }
    return total;
}


/** A moving node whose every slot is empty, over no time. **/
device::cpu::MotionNode emptyMotionNode() {
    device::cpu::MotionNode node {};
    for (std::uint32_t slot = 0; slot < device::cpu::kWidth; ++slot) {
        for (float * plane : { node.lowerX, node.lowerY, node.lowerZ, node.endLowerX, node.endLowerY, node.endLowerZ }) {
            plane[slot] = std::numeric_limits<float>::infinity();
        }
        for (float * plane : { node.upperX, node.upperY, node.upperZ, node.endUpperX, node.endUpperY, node.endUpperZ }) {
            plane[slot] = -std::numeric_limits<float>::infinity();
        }
        node.begin[slot] = std::numeric_limits<float>::infinity();
        node.end[slot] = -std::numeric_limits<float>::infinity();
        node.child[slot] = device::cpu::kEmpty;
        node.count[slot] = 0;
    }
    return node;
}

/** Sets a slot's planes at both ends of its range. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the range's begin, then its end
void setMoving(device::cpu::MotionNode & node, std::uint32_t slot, const LinearBox & box, float begin, float end) {
    node.lowerX[slot] = box.start.lower.x;
    node.lowerY[slot] = box.start.lower.y;
    node.lowerZ[slot] = box.start.lower.z;
    node.upperX[slot] = box.start.upper.x;
    node.upperY[slot] = box.start.upper.y;
    node.upperZ[slot] = box.start.upper.z;
    node.endLowerX[slot] = box.end.lower.x;
    node.endLowerY[slot] = box.end.lower.y;
    node.endLowerZ[slot] = box.end.lower.z;
    node.endUpperX[slot] = box.end.upper.x;
    node.endUpperY[slot] = box.end.upper.y;
    node.endUpperZ[slot] = box.end.upper.z;
    node.begin[slot] = begin;
    node.end[slot] = end;
}

/** A moving node's slot's bounds over its range. **/
LinearBox linearOf(const device::cpu::MotionNode & node, std::uint32_t slot) {
    return LinearBox { .start = Box { .lower = { node.lowerX[slot], node.lowerY[slot], node.lowerZ[slot] },
                           .upper = { node.upperX[slot], node.upperY[slot], node.upperZ[slot] } },
        .end = Box { .lower = { node.endLowerX[slot], node.endLowerY[slot], node.endLowerZ[slot] },
            .upper = { node.endUpperX[slot], node.endUpperY[slot], node.endUpperZ[slot] } } };
}

/** A moving node's children's cost, over the root's area, each weighted by its share of time. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the root's area, then its time span
double movingCost(const MovingHierarchy & hierarchy, std::uint32_t at, double rootArea, double span) {
    double total = 0.0;
    const device::cpu::MotionNode & node = hierarchy.nodes[at];
    for (std::uint32_t slot = 0; slot < device::cpu::kWidth; ++slot) {
        const std::uint32_t child = node.child[slot];
        if (child == device::cpu::kEmpty) {
            continue;
        }
        const double share = span > 0.0 ? static_cast<double>(node.end[slot] - node.begin[slot]) / span : 1.0;
        const double weight = (static_cast<double>(linearOf(node, slot).area()) / rootArea) * share;
        if ((child & device::cpu::kLeaf) != 0) {
            total += weight * static_cast<double>(node.count[slot]);
        } else {
            total += weight + movingCost(hierarchy, child, rootArea, span);
        }
    }
    return total;
}

/** A still binary node's weight as a child to open: its area. **/
float weightOf(const internal::BinaryNode & node, float /* span */) {
    return node.box.area();
}

/** A moving binary node's weight as a child to open: its area times its share of the time. **/
float weightOf(const internal::MovingBinaryNode & node, float span) {
    return span > 0.0F ? node.box.area() * ((node.end - node.begin) / span) : node.box.area();
}

/** Sets a still slot's box from the binary node it holds. **/
void setSlot(device::cpu::Node & node, std::uint32_t slot, const internal::BinaryNode & child) {
    setBox(node, slot, child.box);
}

/** Sets a moving slot's planes and range from the binary node it holds. **/
void setSlot(device::cpu::MotionNode & node, std::uint32_t slot, const internal::MovingBinaryNode & child) {
    setMoving(node, slot, child.box, child.begin, child.end);
}

/** A wide node of either kind whose every slot is empty. **/
template <typename Wide>
Wide emptyOf() {
    if constexpr (std::is_same_v<Wide, device::cpu::MotionNode>) {
        return emptyMotionNode();
    } else {
        return emptyNode();
    }
}

/**
 * The children a binary node's wide node holds. They start as its own two. The child of the
 * greatest weight that is not a leaf is then opened in its place, until there are eight or every
 * child is a leaf. A still child's weight is its area, and a moving child's its area times its
 * share of the span.
 **/
template <typename Binary>
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node, then the hierarchy's time span
std::vector<std::uint32_t> gathered(const Binary & binary, std::uint32_t at, float span) {
    std::vector<std::uint32_t> children { binary.nodes[at].left, binary.nodes[at].right };
    while (children.size() < device::cpu::kWidth) {
        std::size_t widest = children.size();
        float weight = -1.0F;
        for (std::size_t i = 0; i < children.size(); ++i) {
            const auto & child = binary.nodes[children[i]];
            if (!child.leaf && weightOf(child, span) > weight) {
                widest = i;
                weight = weightOf(child, span);
            }
        }
        if (widest == children.size()) {
            break;
        }
        const auto & opened = binary.nodes[children[widest]];
        children[widest] = opened.left;
        children.insert(children.begin() + static_cast<std::ptrdiff_t>(widest) + 1, opened.right);
    }
    return children;
}

/** Adds the wide node of a binary node that is not a leaf, and those below it. Gives its index. **/
template <typename Binary, typename Wide>
std::uint32_t collapse(const Binary & binary, std::uint32_t at, float span, Wide & out) {
    const auto index = static_cast<std::uint32_t>(out.nodes.size());
    out.nodes.push_back(emptyOf<typename decltype(out.nodes)::value_type>());
    const std::vector<std::uint32_t> children = gathered(binary, at, span);
    for (std::uint32_t slot = 0; slot < children.size(); ++slot) {
        const auto & child = binary.nodes[children[slot]];
        std::uint32_t link = 0;
        std::uint32_t count = 0;
        if (child.leaf) {
            link = device::cpu::kLeaf | static_cast<std::uint32_t>(out.references.size());
            count = child.count;
            out.references.insert(out.references.end(), binary.references.begin() + child.first,
                binary.references.begin() + child.first + child.count);
        } else {
            link = collapse(binary, children[slot], span, out);
        }
        // the vector may have grown while the child was added, so the node is found again
        auto & node = out.nodes[index];
        setSlot(node, slot, child);
        node.child[slot] = link;
        node.count[slot] = count;
    }
    return index;
}

/**
 * Collapses a binary hierarchy into a wide one. A hierarchy of one leaf still has a root node,
 * which holds the leaf in its first slot.
 **/
template <typename Binary, typename Wide>
void collapsed(const Binary & binary, float span, Wide & out) {
    if (!binary.nodes.front().leaf) {
        collapse(binary, 0, span, out);
        return;
    }
    auto root = emptyOf<typename decltype(out.nodes)::value_type>();
    setSlot(root, 0, binary.nodes.front());
    root.child[0] = device::cpu::kLeaf;
    root.count[0] = binary.nodes.front().count;
    out.nodes.push_back(root);
    out.references = binary.references;
}

};  // namespace

Hierarchy build(device::CpuDevice & device, const std::vector<Box> & bounds, const Clip & clip, const Options & options) {
    if (!std::isfinite(options.budget) || options.budget < 0.0F) {
        throw std::invalid_argument("a budget of spatial splits must be finite and not negative");
    }
    if (bounds.size() >= device::cpu::kLeaf) {
        throw std::invalid_argument("a hierarchy holds fewer primitives than a leaf's first reference can name");
    }
    Hierarchy out;
    std::vector<internal::Reference> references;
    references.reserve(bounds.size());
    for (std::size_t i = 0; i < bounds.size(); ++i) {
        if (!bounds[i].empty()) {
            references.push_back(internal::Reference { .box = bounds[i], .primitive = static_cast<std::uint32_t>(i) });
            out.bounds.grow(bounds[i]);
        }
    }
    if (references.empty()) {
        out.nodes.push_back(emptyNode());
        return out;
    }
    // the references a leaf can name bound how many spatial splits may add
    const double room = static_cast<double>(device::cpu::kLeaf - references.size());
    const double wanted = std::min(std::floor(static_cast<double>(options.budget) * static_cast<double>(references.size())), room);
    const auto budget = static_cast<std::size_t>(wanted);  // checked: finite, and 0 to the room a leaf names
    const internal::BinaryBuilder builder(device, clip, options, out.bounds.area());
    collapsed(builder.build(std::move(references), out.bounds, budget), 0.0F, out);
    return out;
}

double cost(const Hierarchy & hierarchy) {
    const double rootArea = hierarchy.bounds.area();
    if (!(rootArea > 0.0)) {
        return 0.0;
    }
    return nodeCost(hierarchy, 0, hierarchy.bounds, rootArea);
}

MovingHierarchy buildMoving(device::CpuDevice & device, std::uint32_t count, const Sweep & sweep, float begin, float end, const Options & options) {
    if (!std::isfinite(begin) || !std::isfinite(end) || end < begin) {
        throw std::invalid_argument("a moving hierarchy's time range must be finite and end at or after it begins");
    }
    if (count >= device::cpu::kLeaf) {
        throw std::invalid_argument("a hierarchy holds fewer primitives than a leaf's first reference can name");
    }
    MovingHierarchy out;
    out.begin = begin;
    out.end = end;
    std::vector<internal::MovingReference> references;
    references.reserve(count);
    for (std::uint32_t primitive = 0; primitive < count; ++primitive) {
        const LinearBox box = sweep(primitive, begin, end);
        if (!box.empty()) {
            references.push_back(internal::MovingReference { .box = box, .primitive = primitive });
            out.bounds.grow(box);
        }
    }
    if (references.empty()) {
        out.nodes.push_back(emptyMotionNode());
        return out;
    }
    const internal::TemporalBuilder builder(device, sweep, options);
    collapsed(builder.build(std::move(references), begin, end), end - begin, out);
    return out;
}

double cost(const MovingHierarchy & hierarchy) {
    const double rootArea = hierarchy.bounds.area();
    if (!(rootArea > 0.0)) {
        return 0.0;
    }
    return 1.0 + movingCost(hierarchy, 0, rootArea, static_cast<double>(hierarchy.end) - hierarchy.begin);
}

};  // namespace v3d::moya::accel
