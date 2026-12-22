/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Values.h"

/**
 * Rules that pose a skeleton's joints after its clips have, the values they solve with, and the
 * order they solve in.
 **/
namespace v3d::animation::constraint {

/**
 * What every kind of constraint holds: its name, the joints it reads and writes, and its values
 * before a clip keys them.
 **/
struct Constraint final {
    std::string name;
    std::vector<std::uint16_t> reads{};   /**< the joints it follows, such as a target. Those it writes are left out **/
    std::vector<std::uint16_t> writes{};  /**< the joints it poses. A mask weighs the constraint as it weighs the first **/

    /** The weight, then whatever numbers the kind of constraint has. **/
    std::vector<float> numbers{ 1.0F };

    /** Whether it is on, then whatever switches the kind of constraint has. **/
    std::vector<bool> switches{ true };

    /**
     * @return the values a pose starts with
     **/
    Values rest() const;

    /**
     * @return whether every joint it reads or writes is among this many
     **/
    bool within(std::size_t joints) const;
};

};  // namespace v3d::animation::constraint
