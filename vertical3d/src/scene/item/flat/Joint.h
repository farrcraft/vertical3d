/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>

#include <string>

#include "Pose.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * A 2D joint of a cut-out figure, whose bone runs along +x.
 *
 * It lies in the plane of its figure, which is z = 0 in the space of the Figure above it. One that
 * is in no figure lies in the same plane of the nearest item above it that is not a 2D joint, or of
 * the world. What it takes from a 2D joint above it is measured in that space. One with no 2D joint
 * above it takes the whole of the space.
 *
 * Its numbers are its pose's. The placement every item has stays that of a new item, and nothing
 * reads it.
 **/
class Joint final : public Bone {
 public:
    static constexpr Kind KIND = Kind::Joint2D;

    /**
     * A joint at its parent's origin, whose bone runs a length of 1.
     **/
    Joint();

    Kind kind() const noexcept override;
    glm::vec3 tip() const noexcept override;

    /**
     * The joint's own placement, its rest and what it inherits. valid() takes the rest. The setter
     * moves revision().
     **/
    const Pose& pose() const noexcept;
    void pose(const Pose& pose) noexcept;

    /**
     * What a file and a clip name the joint by, which no other joint of its figure has. It is the
     * name given to it, or the item's name when none is. The names of joints in no figure can be
     * the same.
     **/
    const std::string& rigName() const noexcept;

    /**
     * The name given to the joint for its rig, or an empty one. An item's name is unique in the
     * scene, so a second figure's "root" is an item named "root.001" and is given "root". The
     * setter does not check that the figure has no other of the name, and moves revision().
     **/
    const std::string& givenName() const noexcept;
    void givenName(const std::string& name);

 private:
    Pose pose_;
    std::string givenName_;
};

};  // namespace v3d::editor::scene::item::flat
