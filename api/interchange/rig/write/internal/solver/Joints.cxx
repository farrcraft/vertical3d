/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::rig::write::internal::solver {

Joints::Joints(std::vector<std::size_t> nodes, std::vector<std::optional<std::uint16_t>> above) :
    nodes_(std::move(nodes)),
    above_(std::move(above)) {
}

std::size_t Joints::size() const noexcept {
    return nodes_.size();
}

std::size_t Joints::node(std::uint16_t joint) const {
    return nodes_.at(joint);
}

boost::json::array Joints::nodesOf(const std::vector<std::uint16_t>& joints) const {
    boost::json::array nodes;
    for (const std::uint16_t joint : joints) {
        nodes.emplace_back(nodes_.at(joint));
    }
    return nodes;
}

std::vector<std::uint16_t> Joints::lineOf(std::uint16_t joint) const {
    std::vector<std::uint16_t> line;
    for (std::optional<std::uint16_t> at = joint; at; at = above_.at(*at)) {
        line.push_back(*at);
    }
    return line;
}

std::optional<std::string> Joints::whyNotPosed(const std::vector<std::uint16_t>& joints) {
    if (joints.empty()) {
        return "it poses no joint";
    }
    std::vector<std::uint16_t> sorted = joints;
    std::ranges::sort(sorted);
    if (std::ranges::adjacent_find(sorted) != sorted.end()) {
        return "it poses a joint twice";
    }
    return std::nullopt;
}

std::optional<std::string> Joints::whyNotApart(std::uint16_t joint, const std::vector<std::uint16_t>& posed, const std::string& named) const {
    const std::vector<std::uint16_t> line = lineOf(joint);
    const auto carries = [&line](std::uint16_t each) { return std::ranges::contains(line, each); };
    return std::ranges::any_of(posed, carries) ? std::optional<std::string>("its " + named + " moves with a joint it poses") : std::nullopt;
}

std::optional<std::string> Joints::whyNotLinked(const std::vector<std::uint16_t>& joints) const {
    for (std::size_t index = 1; index < joints.size(); index++) {
        if (joints[index] == joints[index - 1] || !std::ranges::contains(lineOf(joints[index]), joints[index - 1])) {
            return "it lists a joint that does not stand below the one before it";
        }
    }
    return std::nullopt;
}

std::optional<std::string> Joints::whyNotInOrder(const std::vector<std::uint16_t>& joints) const {
    for (std::size_t later = 1; later < joints.size(); later++) {
        for (std::size_t earlier = 0; earlier < later; earlier++) {
            if (std::ranges::contains(lineOf(joints[earlier]), joints[later])) {
                return "it lists a joint before one above it";
            }
        }
    }
    return std::nullopt;
}

};  // namespace v3d::interchange::rig::write::internal::solver
