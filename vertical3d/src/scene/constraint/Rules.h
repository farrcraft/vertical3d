/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "Constraint.h"
#include "List.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::constraint {

/**
 * What a scene's constraints have to hold to, checked against some items and their hierarchy.
 *
 * - A constraint has a name and an id that no other has, and a number within its range for each
 *   setting of its kind.
 * - It poses at least one item, and each one once. Each is there, and none is a 2D joint.
 * - A chain is of joints, each beneath the one before it.
 * - It follows no item that it poses, and none beneath one it poses. That is so of its pole too,
 *   which only some kinds have. A target or a pole that is not there is allowed.
 * - Where an item it follows is does not depend on where an item it poses is, through any number
 *   of parents and other constraints. That is so whatever order they are in, and whether or not
 *   each is on, since a switch and a weight can change later.
 *
 * A failure names the constraint and the items.
 **/
class Rules final {
 public:
    /**
     * @param item gives the item of a document id, or an empty pointer for one that is not there
     * @param parent gives the document id of the item's parent, or 0 for an item with none
     **/
    Rules(const std::function<boost::shared_ptr<item::Item>(std::int64_t)>& item, const std::function<auto(std::int64_t) -> std::int64_t>& parent);

    /**
     * @return nothing, or why the list breaks a rule
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check(const List& list) const;

    /**
     * Check one constraint by itself, whose name and id another may have.
     * @return nothing, or why it breaks a rule
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check(const Constraint& constraint) const;

 private:
    /**
     * Whether an item is beneath another, however far.
     **/
    bool beneath(std::int64_t item, std::int64_t above) const;

    /**
     * What an item is called, or its document id when it is not there.
     **/
    std::string called(std::int64_t item) const;

    [[nodiscard]] static std::expected<void, v3d::type::Failure> numbers(const Constraint& constraint);
    [[nodiscard]] std::expected<void, v3d::type::Failure> posed(const Constraint& constraint) const;
    [[nodiscard]] std::expected<void, v3d::type::Failure> chained(const Constraint& constraint) const;

    /**
     * Check what a constraint reads: its target or its pole, or 0 for neither.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> followed(const Constraint& constraint, std::int64_t read) const;

    /**
     * Check that no item a constraint reads is placed by one it poses.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> acyclic(const Constraint& constraint, const List& list) const;

    /**
     * @return the items that say where one is: its parent, and what the constraints that pose it
     *         follow
     **/
    std::vector<std::int64_t> placing(std::int64_t item, const List& list) const;

    /**
     * Name the items passed through on the way to one.
     * @param reached each item, with the place here of the one it was come to from
     **/
    std::string through(const std::vector<std::pair<std::int64_t, std::size_t>>& reached, std::size_t at) const;

    std::function<boost::shared_ptr<item::Item>(std::int64_t)> item_;
    std::function<auto(std::int64_t) -> std::int64_t> parent_;
};

};  // namespace v3d::editor::scene::constraint
