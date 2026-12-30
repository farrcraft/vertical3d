/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Vertices.h>
#include <api/interchange/rig/write/Weighed.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

/**
 * An attachment's points as a file holds them: weighted to joints, or placed in the space of the
 * slot's joint.
 **/
struct Bound final {
    std::vector<glm::vec2> positions{};
    std::optional<Weighed> weighed{};         /**< none for points that move with the slot's joint alone **/
    std::vector<glm::mat4> inverseBinds{};    /**< by joint of the rig, for weighted points **/

    /**
     * Whether some joint is bound in a pose other than the setup pose, so that the points are in a
     * space of their own.
     **/
    bool apart{ false };

    /**
     * Whether some point that no joint weights is written as weighted to the slot's joint.
     **/
    bool leans{ false };
    glm::mat3 place{ 1.0F };                  /**< what the points were moved by, which their offsets turn by **/
    std::size_t lost{ 0 };                    /**< how many points had more influences than are kept **/

    /**
     * @param points the attachment's points
     * @param joint the joint of the slot it is on
     * @param setup where the joints stand
     * @return the points, or why they cannot be written
     **/
    static std::expected<Bound, v3d::type::Failure> of(const v3d::animation::rig::attachment::Vertices& points, std::uint16_t joint, const Setup& setup);
};

};  // namespace v3d::interchange::rig::write::internal
