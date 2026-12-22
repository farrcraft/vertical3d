/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Skeleton.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Constraint.h"

namespace v3d::animation::constraint {

/**
 * Checks the order a list of constraints solves in, and suggests one. Nothing calls it while a
 * figure plays, as constraints always solve in the order they are listed.
 *
 * A constraint reads what another writes when that one poses a joint it reads, a joint above one it
 * reads, or a joint above one it poses. Two constraints that pose one joint have no order between
 * them, unless one reads another joint the other poses.
 *
 * It reads joints alone. A rig's slider can also change a slot or another constraint's values, and
 * the author lists it before what uses those.
 **/
class Order final {
 public:
    /**
     * A constraint that reads what one listed after it writes, so it solves with a joint that has
     * not been posed yet.
     **/
    struct Late final {
        std::size_t reader;   /**< the constraint's place in the list **/
        std::size_t writer;   /**< the place of the one after it **/
        std::uint16_t joint;  /**< the joint the writer poses **/
    };

    /**
     * Read the constraints of a skeleton, as they are now.
     **/
    explicit Order(const Skeleton& skeleton);

    /**
     * Read the constraints of a rig, as they are now. Those of every skin are read together.
     **/
    explicit Order(const rig::Rig& rig);

    /**
     * The order with every constraint after those whose joints it reads. Constraints with no order
     * between them stay as they are listed. In a loop, the first listed goes first.
     *
     * @return the place in the list of each constraint, in the order suggested
     **/
    std::vector<std::size_t> suggested() const;

    /**
     * @return what the list has in the wrong order, by reader and then by writer. A loop has at
     *         least one in any order
     **/
    std::vector<Late> late() const;

 private:
    /**
     * Work out which constraint reads what which other one writes.
     *
     * @param constraints in the order they are listed
     * @param parents each joint's parent, or -1
     **/
    void relate(const std::vector<Constraint>& constraints, const std::vector<std::int32_t>& parents);

    /**
     * Whether each constraint of some waits for each other of them, itself or through the rest.
     *
     * @param left the places of those that are not yet in order
     * @return by reader and then by writer, over the whole list
     **/
    std::vector<std::vector<bool>> waiting(const std::vector<std::size_t>& left) const;

    /**
     * For each reader and then each writer, the joint the writer poses that the reader reads.
     **/
    std::vector<std::vector<std::optional<std::uint16_t>>> reads_;
};

};  // namespace v3d::animation::constraint
