/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>

#include "Item.h"

namespace v3d::editor::scene::item {

/**
 * An item that stands at a rest pose when nothing poses it, and draws as a bone of a length.
 *
 * The rest is measured in the space of the item's parent. The item's own placement, and every key
 * of it, is measured from the rest, part by part. The translation is added to the rest's along the
 * parent's axes, the rotation turns the item about the axes the rest gives it, and the scale
 * multiplies the rest's. A placement of nothing leaves the item at its rest, so a change of the
 * rest carries the item's keys with it.
 *
 * It is what each kind of joint has in common. A kind adds which way its bone runs. No curve drives
 * the rest or the length.
 **/
class Bone : public Item {
 public:
    /**
     * Whether a bone can have a rest: every number is finite, the rotation is one, and the scale is
     * zero on no axis. A placement cannot be measured from a scale of zero.
     **/
    static bool valid(const v3d::type::Transform& rest) noexcept;

    /**
     * Whether a bone can have a length, which is finite and not below zero.
     **/
    static bool valid(float length) noexcept;

    /**
     * The rest, which valid() takes. A new bone's is at its parent's origin. The setter leaves the
     * placement as it is, so the bone moves, and moves revision().
     **/
    const v3d::type::Transform& rest() const noexcept;
    void rest(const v3d::type::Transform& rest) noexcept;

    /**
     * How far the bone runs from its origin, which valid() takes. A new bone's is 1. The setter
     * moves revision().
     **/
    float length() const noexcept;
    void length(float length) noexcept;

 protected:
    Bone();

 private:
    v3d::type::Transform rest_;
    float length_ = 1.0F;
};

/**
 * @return an item as a bone, or null when it is of a kind that is not one, or there is no item
 **/
const Bone* asBone(const Item& item) noexcept;
Bone* asBone(Item* item) noexcept;

/**
 * Where a bone stands in its parent's space.
 * @param own its placement, measured from the rest
 **/
v3d::type::Transform posed(const v3d::type::Transform& rest, const v3d::type::Transform& own);

/**
 * The placement that puts a bone where it is to stand, measured from its rest. It undoes posed().
 * @param rest a rest Bone::valid() takes
 * @param stands where the bone is to stand in its parent's space
 **/
v3d::type::Transform fromRest(const v3d::type::Transform& rest, const v3d::type::Transform& stands);

/**
 * The rest that puts a bone where it is to stand and leaves its placement as it is. It is how a
 * bone given another parent stays where it was.
 *
 * On an axis where the bone's own scale, or the scale it is to stand at, is zero, no rest puts it
 * there, and the rest keeps the scale it had.
 *
 * @param rest the rest the bone has
 * @param own its placement, measured from the rest
 * @param stands where the bone is to stand in its parent's space
 **/
v3d::type::Transform restFor(const v3d::type::Transform& rest, const v3d::type::Transform& own, const v3d::type::Transform& stands);

};  // namespace v3d::editor::scene::item
