/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/scene/item/Joint.h>

#include "Parts.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::control::rig {

/**
 * The rows of what a joint has beside its placement.
 **/
class JointRows final {
 public:
    explicit JointRows(const Parts& parts);

    /**
     * Draw a joint's rest, then its length and the axis its bone runs along. A new rest moves the
     * joint and keeps its own numbers and keys, which are measured from it. A new axis turns
     * nothing. A value the joint cannot have is not taken.
     **/
    void draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Joint>& joint);

 private:
    void bone(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Joint>& joint) const;

    Parts parts_;
    // the joint the rest's angles were last shown for, and the angles, which the next are read
    // closest to
    boost::shared_ptr<const scene::item::Joint> turned_;
    glm::vec3 angles_{ 0.0F };
};

};  // namespace v3d::editor::control::rig
