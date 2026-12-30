/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Curve.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <vector>

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::item::flat::outline {

/**
 * A curve that joints of the figure can be placed along.
 *
 * Its curve is a Bezier curve with z = 0, in the space of the joint its slot stands on. A point of
 * it has three controls: its left handle, the point and its right handle.
 *
 * A path with no binds moves with its slot's joint alone. In one with binds, a control follows the
 * joints it has influences on, and one with none that is bound follows the slot's joint.
 **/
struct Path final {
    /**
     * How many controls each point of the curve has.
     **/
    static constexpr std::size_t CONTROLS = 3;

    /**
     * A joint, by its document id, and its share of a control.
     **/
    struct Influence final {
        std::int64_t joint = 0;
        float weight = 1.0F;

        bool operator==(const Influence& other) const = default;
    };

    /**
     * Where a joint stood when the path was bound to it.
     **/
    struct Bind final {
        std::int64_t joint = 0;         /**< its document id **/
        glm::mat3 matrix{ 1.0F };       /**< from the space of the points to the joint's own **/

        bool operator==(const Bind& other) const = default;
    };

    v3d::curve::Curve curve{};
    std::vector<Bind> binds{};                          /**< one for each joint at most **/
    std::vector<std::vector<Influence>> influences{};   /**< one list for each control, or none for a path never bound **/

    /**
     * Whether a distance along the path is a true one as the path stands. Otherwise it is measured
     * by the lengths in the setup pose.
     **/
    bool constantSpeed = true;

    bool operator==(const Path& other) const = default;

    /**
     * Whether the curve can be drawn in the plane and the binds and influences can be used.
     *
     * @return nothing, or a failure that says what is wrong, to follow the path's name
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check() const;
};

};  // namespace v3d::editor::scene::item::flat::outline
