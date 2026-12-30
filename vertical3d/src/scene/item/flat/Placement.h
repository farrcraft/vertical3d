/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Pose.h>

#include <optional>

#include "Inherit.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * The numbers of a 2D joint: a translation, one angle, a scale and a shear, in the plane it lies
 * in.
 *
 * Angles are in degrees, counter-clockwise, with y up. The shear turns the x and y axes on their
 * own, after the rotation. An angle is held as it is given, so one past half a turn stays so.
 **/
struct Placement final {
    glm::vec2 translation{ 0.0F };
    float rotation = 0.0F;
    glm::vec2 scale{ 1.0F };
    glm::vec2 shear{ 0.0F };

    bool operator==(const Placement& other) const = default;
};

/**
 * Whether a 2D joint can have a rest: every number is finite, and the scale is zero on no axis. A
 * placement cannot be measured from a scale of zero.
 **/
bool valid(const Placement& rest) noexcept;

/**
 * A placement in the engine's form, whose angles are in radians.
 **/
v3d::animation::rig::Pose::Joint engine(const Placement& placement, Inherit inherit);

/**
 * Where a 2D joint stands relative to its parent. The translations, the angles and the shears of
 * its rest and its own placement add, and the scales multiply.
 * @param own its placement, measured from the rest
 **/
Placement posed(const Placement& rest, const Placement& own);

/**
 * The placement that puts a 2D joint where it is to stand, measured from its rest. It undoes
 * posed().
 * @param rest a rest valid() takes
 **/
Placement fromRest(const Placement& rest, const Placement& stands);

/**
 * The rest that puts a 2D joint where it is to stand and leaves its own placement as it is. On an
 * axis where no scale of the rest puts it there, the rest keeps the scale it had.
 * @param rest the rest the joint has
 * @param own its placement, measured from the rest
 **/
Placement restFor(const Placement& rest, const Placement& own, const Placement& stands);

/**
 * A joint's matrix in its figure's space, by the rule the engine places a rig's joints with.
 * @param stands where the joint stands relative to its parent
 * @param inherit what it takes from the parent
 * @param parent the parent's matrix in the same space, or null for a joint with none, which
 *        takes the whole of the space
 **/
glm::mat3 compose(const Placement& stands, Inherit inherit, const glm::mat3* parent);

/**
 * Where a joint stands relative to its parent, from its matrix in its figure's space. It undoes
 * compose().
 *
 * Many placements give one matrix. The one returned has the angle nearest to that of `like`, and
 * mirrors the axis `like` mirrors. Its x axis has the shear of `like`, unless the joint refuses
 * its parent's scale.
 *
 * @param world the joint's matrix in the figure's space
 * @param parent the parent's, or null for none
 * @param inherit what the joint takes from the parent
 * @param like where the joint last stood
 * @return the placement, or nothing when the parent is scaled to nothing
 **/
std::optional<Placement> localise(const glm::mat3& world, const glm::mat3* parent, Inherit inherit, const Placement& like);

/**
 * A matrix of a plane as one of the space the plane lies in, at z = 0.
 **/
glm::mat4 inSpace(const glm::mat3& plane);

/**
 * The part of a matrix that lies in the plane at z = 0. What it holds along z is left out.
 **/
glm::mat3 inPlane(const glm::mat4& space);

};  // namespace v3d::editor::scene::item::flat
