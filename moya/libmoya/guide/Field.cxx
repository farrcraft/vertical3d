/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/guide/Field.h>

#include <moya/libmoya/guide/Quadtree.h>
#include <moya/libmoya/guide/internal/Words.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/guide/SpaceNode.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::guide {

using internal::kHalfBits;
using internal::Words;
using kernel::guide::kNoNode;

namespace {

/** Appends a 64-bit integer to words, its low half first. **/
void push(std::vector<std::uint32_t> & words, std::uint64_t value) {
    words.push_back(static_cast<std::uint32_t>(value));
    words.push_back(static_cast<std::uint32_t>(value >> kHalfBits));
}

/** Appends a count of 64-bit integers, then each. **/
void push(std::vector<std::uint32_t> & words, const std::vector<std::uint64_t> & values) {
    words.push_back(static_cast<std::uint32_t>(values.size()));
    for (const std::uint64_t value : values) {
        push(words, value);
    }
}

/** Appends a quadtree: its count of nodes, then each node's four children and four sums. **/
void push(std::vector<std::uint32_t> & words, const Quadtree & tree) {
    words.push_back(static_cast<std::uint32_t>(tree.size()));
    for (const QuadNode & node : tree) {
        words.insert(words.end(), node.children.begin(), node.children.end());
        for (const std::uint64_t sum : node.sums) {
            push(words, sum);
        }
    }
}

};  // namespace

Field::Field(const glm::vec3 & lower, const glm::vec3 & upper) {
    const glm::vec3 extent = upper - lower;
    const float side = std::max({ extent.x, extent.y, extent.z });
    side_ = side > 0.0F ? side : 1.0F;
    lower_ = (0.5F * (lower + upper)) - glm::vec3 { 0.5F * side_ };
    regions_.push_back(Region { .training = refined({}) });
    flatten();
}

kernel::guide::Field Field::view() {
    return kernel::guide::Field {
        .lower = lower_,
        .side = side_,
        .space = { .data = space_.data(), .size = static_cast<std::uint32_t>(space_.size()) },
        .sampling = { .data = sampling_.data(), .size = static_cast<std::uint32_t>(sampling_.size()) },
        .training = { .data = training_.data(), .size = static_cast<std::uint32_t>(training_.size()) },
        .sums = { .data = sums_.data(), .size = static_cast<std::uint32_t>(sums_.size()) },
        .counts = { .data = counts_.data(), .size = static_cast<std::uint32_t>(counts_.size()) },
    };
}

void Field::update(std::uint32_t samples) {
    for (std::size_t i = 0; i < regions_.size(); ++i) {
        Region & region = regions_[i];
        if (region.left != kNoNode) {
            continue;
        }
        const std::span<const std::uint64_t> sums { sums_.data() + (4U * static_cast<std::size_t>(region.trainingAt)), 4U * region.training.size() };
        region.sampling = learned(region.training, sums);
        region.count = counts_[i];
    }
    const double most = kSplitCount * std::sqrt(static_cast<double>(samples));
    // a split appends its halves, which the loop reaches in turn and may split again
    for (std::size_t i = 0; i < regions_.size(); ++i) {
        if (regions_[i].left != kNoNode || !(static_cast<double>(regions_[i].count) > most)) {
            continue;
        }
        const auto left = static_cast<std::uint32_t>(regions_.size());
        Region half {
            .axis = (regions_[i].axis + 1U) % 3U,
            .count = regions_[i].count / 2U,
            .sampling = std::move(regions_[i].sampling),
        };
        regions_[i].left = left;
        regions_[i].sampling.clear();
        regions_[i].training.clear();
        regions_.push_back(half);
        regions_.push_back(std::move(half));
    }
    for (Region & region : regions_) {
        if (region.left == kNoNode) {
            region.training = refined(region.sampling);
        }
    }
    flatten();
}

void Field::flatten() {
    space_.clear();
    sampling_.clear();
    training_.clear();
    for (std::size_t i = 0; i < regions_.size(); ++i) {
        Region & region = regions_[i];
        kernel::guide::SpaceNode node { .left = region.left, .axis = region.axis };
        if (region.left == kNoNode) {
            if (total(region.sampling) > 0U) {
                node.sampling = static_cast<std::uint32_t>(sampling_.size());
                appendSampling(region.sampling, sampling_);
            }
            if (!frozen_) {
                region.trainingAt = static_cast<std::uint32_t>(training_.size());
                node.training = region.trainingAt;
                appendTraining(region.training, training_);
            }
        }
        space_.push_back(node);
    }
    sums_.assign(4U * training_.size(), 0U);
    counts_.assign(frozen_ ? 0U : regions_.size(), 0U);
}

void Field::freeze() {
    frozen_ = true;
    for (Region & region : regions_) {
        region.training.clear();
        region.trainingAt = 0U;
    }
    flatten();
}

Field::Taken Field::taken() const {
    return Taken { .sums = sums_, .counts = counts_ };
}

void Field::restore(const Taken & taken) {
    if (taken.sums.size() != sums_.size() || taken.counts.size() != counts_.size()) {
        throw std::invalid_argument("a guiding field restored to what another iteration took");
    }
    sums_ = taken.sums;
    counts_ = taken.counts;
}

std::vector<std::uint32_t> Field::words() const {
    std::vector<std::uint32_t> out { std::bit_cast<std::uint32_t>(lower_.x), std::bit_cast<std::uint32_t>(lower_.y), std::bit_cast<std::uint32_t>(lower_.z),
        std::bit_cast<std::uint32_t>(side_), frozen_ ? 1U : 0U, static_cast<std::uint32_t>(regions_.size()) };
    for (const Region & region : regions_) {
        out.push_back(region.left);
        out.push_back(region.axis);
        push(out, region.count);
        push(out, region.sampling);
        push(out, region.training);
    }
    push(out, sums_);
    push(out, counts_);
    return out;
}

std::optional<Field> Field::read(std::span<const std::uint32_t> words) {
    Words in(words);
    Field out;
    out.lower_ = glm::vec3 { std::bit_cast<float>(in.next()), std::bit_cast<float>(in.next()), std::bit_cast<float>(in.next()) };
    out.side_ = std::bit_cast<float>(in.next());
    out.frozen_ = in.next() != 0U;
    const std::uint32_t regions = in.next();
    if (!(out.side_ > 0.0F) || regions == 0U) {
        in.refuse();
    }
    for (std::uint32_t i = 0; in.ok() && i < regions; ++i) {
        Region region { .left = in.next(), .axis = in.next() };
        region.count = in.wide();
        region.sampling = in.tree();
        region.training = in.tree();
        // a node's halves come after it, an inner node holds no quadtree, and a leaf holds a
        // training quadtree unless the field is frozen
        const bool inner = region.left != kNoNode;
        const bool placed = !inner || (region.left > i && region.left + 1U < regions && region.sampling.empty());
        const bool trains = !inner && !out.frozen_;
        if (region.axis > 2U || !placed || region.training.empty() == trains) {
            in.refuse();
        }
        out.regions_.push_back(std::move(region));
    }
    const std::vector<std::uint64_t> sums = in.wides();
    const std::vector<std::uint64_t> counts = in.wides();
    if (!in.whole()) {
        return std::nullopt;
    }
    out.flatten();
    if (sums.size() != out.sums_.size() || counts.size() != out.counts_.size()) {
        return std::nullopt;
    }
    out.sums_ = sums;
    out.counts_ = counts;
    return out;
}

};  // namespace v3d::moya::guide
