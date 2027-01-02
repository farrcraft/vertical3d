/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

/**
 * Reads constraints from V3D_rig into a skeleton or a rig, with the keys clips give them, and
 * names the kinds for what writes them.
 **/
namespace v3d::interchange::rig::constraint {

/**
 * One kind of constraint as V3D_rig names it, and where the fields a clip can key are among the
 * constraint's numbers and switches.
 **/
struct Kind final {
    /**
     * A field a clip can key.
     **/
    struct Value final {
        std::string_view field;
        std::size_t index{ 0 };  /**< the first of its numbers, or its switch **/
        std::size_t width{ 1 };  /**< how many numbers it holds, or 0 for a switch **/
    };

    std::string_view type;
    std::span<const Value> values;  /**< all but weight and on, which every kind has **/
    bool springs{ false };          /**< whether a clip can reset it **/

    /**
     * @return where a field is, or nothing for one a clip cannot key
     **/
    std::optional<Value> find(std::string_view field) const;

    /**
     * @param index into the constraint's numbers
     * @return the field that number is part of, or nothing when a clip cannot key it
     **/
    std::optional<Value> number(std::size_t index) const;

    /**
     * @param index into the constraint's switches
     * @return the field that switch is, or nothing when a clip cannot key it
     **/
    std::optional<Value> toggle(std::size_t index) const;
};

};  // namespace v3d::interchange::rig::constraint
