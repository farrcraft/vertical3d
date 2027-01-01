/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <cstdint>
#include <expected>
#include <vector>

#include <glm/mat3x3.hpp>

namespace v3d::editor::command::figure::bone {

/**
 * A 2D joint that moves away from what follows it, or that gives it to another joint.
 **/
struct Shift final {
    std::int64_t from = 0;      /**< the document id of the joint **/
    std::int64_t to = 0;        /**< that of the joint that is followed afterwards, which can be the same **/
    glm::mat3 by{ 1.0F };       /**< from the space of the first joint as it stood to that of the second as it stands **/
};

/**
 * Change what a slot holds so that it stays where it is on a joint that stands elsewhere. The
 * slot's joint is not changed.
 *
 * @param slot the slot's id
 * @param by from the space of its joint to the space of the one it goes to
 * @return whether all of it stays, or whether some would need a shear, or why none can
 **/
[[nodiscard]] std::expected<bool, v3d::type::Failure> carry(scene::item::flat::Setup* setup, std::int64_t slot, const glm::mat3& by);

/**
 * Change a figure's setup so that everything it shows stays where it is while joints move.
 *
 * The slots on each joint go to the one that is followed afterwards, and so does whatever is bound
 * to it. Where something is bound to both, the second takes the weights of the first as well. A
 * mesh that a weld holds to one bound to the second follows it from where that one does.
 *
 * @param shifts one for each joint at most
 * @return as carry() of one slot
 **/
[[nodiscard]] std::expected<bool, v3d::type::Failure> carry(scene::item::flat::Setup* setup, const std::vector<Shift>& shifts);

};  // namespace v3d::editor::command::figure::bone
