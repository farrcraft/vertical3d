/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 * An item, the pose the scene shows it with, and the one it is to have.
 **/
struct Posing final {
    boost::shared_ptr<scene::item::Item> item;
    scene::Pose shown;
    scene::Pose wanted;

    /**
     * @return whether it is posed so already
     **/
    bool still() const {
        return shown.flat && wanted.flat ? same(shown.flat->own, wanted.flat->own) : same(shown.placement, wanted.placement);
    }
};

};  // namespace v3d::editor::command::chain
