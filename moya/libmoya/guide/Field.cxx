/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/guide/Field.h>

#include <moya/libmoya/guide/Quadtree.h>
#include <moya/libmoya/kernel/guide/Field.h>
#include <moya/libmoya/kernel/guide/SpaceNode.h>
#include <moya/libmoya/kernel/guide/Square.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::guide {

using kernel::guide::kNoNode;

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
            region.trainingAt = static_cast<std::uint32_t>(training_.size());
            node.training = region.trainingAt;
            appendTraining(region.training, training_);
        }
        space_.push_back(node);
    }
    sums_.assign(4U * training_.size(), 0U);
    counts_.assign(regions_.size(), 0U);
}

};  // namespace v3d::moya::guide
