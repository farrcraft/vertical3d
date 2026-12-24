/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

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

    /**
     * The way the bone runs. The setter does not turn the joint, and moves revision().
     **/
    Axis axis() const noexcept;
    void axis(Axis axis) noexcept;

    /**
     * @return where the bone ends, in the joint's own space. A joint added to the end of it rests
     *         there
     **/
    glm::vec3 tip() const noexcept;

 private:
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

};  // namespace v3d::editor::scene::item
