/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Keys.h>
#include <api/interchange/rig/constraint/Kind.h>
#include <api/interchange/rig/write/internal/Reading.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::rig::write::internal::solver {

/**
 * Turns the keys a clip has of constraints into the channels of an animation.
 **/
class Keyed final {
 public:
    /**
     * A constraint that is written. What it points to outlives this.
     **/
    struct Listed final {
        const constraint::Kind* kind{ nullptr };
        const v3d::animation::constraint::Constraint* held{ nullptr };
        std::size_t place{ 0 };  /**< its index in the file **/
    };

    /**
     * @param constraints each constraint by its index, or nothing for one that is left out and has
     *        a note that says so
     * @param list the pointer to the file's list of them, such as "/extensions/V3D_rig/constraints"
     **/
    Keyed(std::vector<std::optional<Listed>> constraints, std::string list);

    /**
     * Add a channel for each field whose numbers or switch are keyed.
     **/
    void add(const v3d::animation::constraint::Keys& keys, const Reading& reading) const;

    /**
     * @return the resets as V3D_rig lists them on an animation
     **/
    boost::json::array resets(const v3d::animation::constraint::Keys& keys, const Reading& reading) const;

 private:
    const Listed* at(std::size_t constraint) const;
    std::string pointer(const Listed& listed, const constraint::Kind::Value& field) const;
    void addNumber(const v3d::animation::constraint::Keys::Number& number, const Reading& reading) const;
    void addSwitch(const v3d::animation::constraint::Keys::Switch& keyed, const Reading& reading) const;

    std::vector<std::optional<Listed>> constraints_;
    std::string list_;
};

};  // namespace v3d::interchange::rig::write::internal::solver
