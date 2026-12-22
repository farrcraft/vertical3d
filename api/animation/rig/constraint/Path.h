/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/curve/Basis.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::animation::rig {

namespace attachment {

struct Path;

};  // namespace attachment

struct Rig;

};  // namespace v3d::animation::rig

namespace v3d::animation::rig::constraint {

/**
 * Lays joints of a rig along the path a slot shows.
 *
 * Each joint is put on the path and turned so that its x axis points along it. A slot that shows
 * no path, or stands on a joint the skin leaves out, changes nothing, and neither does a path with
 * no length.
 **/
class Path final : public Solver {
 public:
    static constexpr std::size_t POSITION = animation::constraint::Path::POSITION;
    static constexpr std::size_t SPACING = animation::constraint::Path::SPACING;
    static constexpr std::size_t TRANSLATION = 3;  /**< the first of two numbers, the weight on x and y **/
    static constexpr std::size_t ROTATION = 5;     /**< the number that weighs the rotation **/
    static constexpr std::size_t OFFSET = 6;       /**< the number that holds the angle added to each joint, in radians **/

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::vector<std::uint16_t> joints{};  /**< the joints along the path, each after any joint above it **/
        std::uint16_t slot{ 0 };              /**< the slot that shows the path **/

        /**
         * How the joints stand on the path. A chain uses each joint's Joint::length.
         **/
        animation::constraint::Layout layout{};
        float weight{ 1.0F };                 /**< multiplies each of the weights below **/
        float position{ 0.0F };               /**< where along the path the first joint stands **/

        /**
         * How far along the path each joint stands past the one before it. In a chain, past where
         * the one before it ends.
         **/
        float spacing{ 0.0F };
        glm::vec2 translation{ 1.0F };        /**< the weight on each axis of the rig's space **/
        float rotation{ 1.0F };

        /**
         * The angle each joint is turned by from the path, counter-clockwise, and clockwise when
         * the joint the slot stands on is mirrored.
         **/
        float offset{ 0.0F };
        bool on{ true };
    };

    /**
     * @param rig the joints, slots, skins and attachments. The joints that move any path the slot
     *            can show are listed as read, so make the constraint again when those change
     * @param settings what the constraint is set up with
     **/
    Path(const Rig& rig, const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static animation::constraint::Constraint constraintOf(const Rig& rig, const Settings& settings);

    /**
     * The joints that move any path the slot can show, but those the constraint poses.
     **/
    static std::vector<std::uint16_t> movers(const Rig& rig, const Settings& settings);

    /**
     * A path's control points as a curve, or one with no points when they do not make a curve.
     **/
    static curve::BasisCurve curveOf(const std::vector<glm::vec2>& points, bool closed);

    /**
     * The lengths a path measures distances by, or none for one that measures them truly.
     **/
    static std::vector<float> measuredBy(const attachment::Path& path, std::size_t segments);

    Settings settings_;
};

};  // namespace v3d::animation::rig::constraint
