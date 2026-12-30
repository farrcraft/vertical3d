/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "Bone.h"
#include "Item.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

/**
 * A joint of a skeleton, which places and turns whatever is beneath it.
 *
 * A skeleton is not an item of its own. It is a topmost joint and every joint beneath it. Any item
 * may be a joint's parent, and a joint may be any item's.
 *
 * Its placement is measured from its rest. The translation is added to the rest's along the
 * parent's axes, the rotation turns the joint about the axes the rest gives it, and the scale
 * multiplies the rest's.
 **/
class Joint final : public Bone {
 public:
    static constexpr Kind KIND = Kind::Joint;

    /**
     * Which way the bone runs from the joint, along one of the joint's own axes.
     **/
    enum class Axis : std::uint8_t { X, Y, Z, MinusX, MinusY, MinusZ };

    /**
     * Every axis, in the order a list offers them.
     **/
    static constexpr std::array<Axis, 6> AXES = { Axis::X, Axis::Y, Axis::Z, Axis::MinusX, Axis::MinusY, Axis::MinusZ };

    /**
     * A joint at its parent's origin, whose bone runs a length of 1 along +x.
     **/
    Joint();

    Kind kind() const noexcept override;

    using Bone::valid;

    /**
     * Whether a joint can have a rest: every number is finite, the rotation is one, and the scale
     * is zero on no axis. A placement cannot be measured from a scale of zero.
     **/
    static bool valid(const v3d::type::Transform& rest) noexcept;

    /**
     * The rest, which valid() takes. A new joint's is at its parent's origin. The setter leaves the
     * placement as it is, so the joint moves, and moves revision().
     **/
    const v3d::type::Transform& rest() const noexcept;
    void rest(const v3d::type::Transform& rest) noexcept;

    /**
     * The way the bone runs. The setter does not turn the joint, and moves revision().
     **/
    Axis axis() const noexcept;
    void axis(Axis axis) noexcept;

    glm::vec3 tip() const noexcept override;

 private:
    v3d::type::Transform rest_;
    Axis axis_ = Axis::X;
};

/**
 * @return an axis's name: its letter, after a minus sign for one that runs the other way, such as
 *         "x" and "-x"
 **/
std::string_view name(Joint::Axis axis) noexcept;

/**
 * @return the axis a name gives, or nothing for a name that is not one of the six
 **/
std::optional<Joint::Axis> axisNamed(std::string_view text) noexcept;

/**
 * @return the way an axis runs in the joint's own space, with a length of 1
 **/
glm::vec3 along(Joint::Axis axis) noexcept;

/**
 * Where a joint stands in its parent's space.
 * @param own its placement, measured from the rest
 **/
v3d::type::Transform posed(const v3d::type::Transform& rest, const v3d::type::Transform& own);

/**
 * The placement that puts a joint where it is to stand, measured from its rest. It undoes posed().
 * @param rest a rest Joint::valid() takes
 * @param stands where the joint is to stand in its parent's space
 **/
v3d::type::Transform fromRest(const v3d::type::Transform& rest, const v3d::type::Transform& stands);

/**
 * The rest that puts a joint where it is to stand and leaves its placement as it is. It is how a
 * joint given another parent stays where it was.
 *
 * On an axis where the joint's own scale, or the scale it is to stand at, is zero, no rest puts it
 * there, and the rest keeps the scale it had.
 *
 * @param rest the rest the joint has
 * @param own its placement, measured from the rest
 * @param stands where the joint is to stand in its parent's space
 **/
v3d::type::Transform restFor(const v3d::type::Transform& rest, const v3d::type::Transform& own, const v3d::type::Transform& stands);

};  // namespace v3d::editor::scene::item
