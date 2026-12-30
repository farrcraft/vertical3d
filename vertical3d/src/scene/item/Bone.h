/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Item.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

/**
 * An item that stands at a rest pose when nothing poses it, and draws as a bone of a length.
 *
 * The rest is measured in the space of the item's parent. The item's own numbers, and every key of
 * them, are measured from the rest, part by part. Numbers that change nothing leave the item at its
 * rest, so a change of the rest carries the item's keys with it.
 *
 * It is what each kind of joint has in common. A kind adds the rest itself, and which way its bone
 * runs. No curve drives the rest or the length.
 **/
class Bone : public Item {
 public:
    /**
     * Whether a bone can have a length, which is finite and not below zero.
     **/
    static bool valid(float length) noexcept;

    /**
     * How far the bone runs from its origin, which valid() takes. A new bone's is 1. The setter
     * moves revision().
     **/
    float length() const noexcept;
    void length(float length) noexcept;

    /**
     * @return where the bone ends, in the joint's own space. A joint added to the end of it rests
     *         there
     **/
    virtual glm::vec3 tip() const noexcept = 0;

 protected:
    Bone();

 private:
    float length_ = 1.0F;
};

};  // namespace v3d::editor::scene::item
