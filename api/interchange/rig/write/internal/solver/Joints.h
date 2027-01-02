/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/json.hpp>

/**
 * Writes what a skeleton's constraints and a rig's have in V3D_rig in the same words.
 **/
namespace v3d::interchange::rig::write::internal::solver {

/**
 * The joints that constraints name, by the document's nodes that they are.
 *
 * Each check gives why the reader would refuse a constraint, to follow "is left out, since", or
 * nothing when it would not.
 **/
class Joints final {
 public:
    /**
     * @param nodes each joint's node
     * @param above by joint: the nearest joint above it, or none for one at the top
     **/
    Joints(std::vector<std::size_t> nodes, std::vector<std::optional<std::uint16_t>> above);

    std::size_t size() const noexcept;
    std::size_t node(std::uint16_t joint) const;
    boost::json::array nodesOf(const std::vector<std::uint16_t>& joints) const;

    /**
     * @return the joint and every one it stands below, from itself up
     **/
    std::vector<std::uint16_t> lineOf(std::uint16_t joint) const;

    /**
     * Check a list of joints a constraint poses: there is one at least, and each is there once.
     **/
    static std::optional<std::string> whyNotPosed(const std::vector<std::uint16_t>& joints);

    /**
     * Check that a joint the constraint reads does not move with one that it poses.
     *
     * @param joint the one it reads
     * @param posed the ones it poses
     * @param named what the constraint uses the joint as, such as "target"
     **/
    std::optional<std::string> whyNotApart(std::uint16_t joint, const std::vector<std::uint16_t>& posed, const std::string& named) const;

    /**
     * Check that each joint stands below the one before it.
     **/
    std::optional<std::string> whyNotLinked(const std::vector<std::uint16_t>& joints) const;

    /**
     * Check that no joint is listed before one above it.
     **/
    std::optional<std::string> whyNotInOrder(const std::vector<std::uint16_t>& joints) const;

 private:
    std::vector<std::size_t> nodes_;
    std::vector<std::optional<std::uint16_t>> above_;
};

};  // namespace v3d::interchange::rig::write::internal::solver
