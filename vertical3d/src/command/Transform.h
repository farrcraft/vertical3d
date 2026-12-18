/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>

#include <string>
#include <vector>

#include "Command.h"
#include "Placement.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A change of items' placements: one gesture of a manipulator, or placements set to values.
 * It holds where each item was before the change and where it is after it.
 *
 * A drag is applied one motion event at a time while it happens, so by the time the
 * command is made the change is already done. The command records the placements at both
 * ends of the gesture rather than the offset. A change of several items is one command,
 * so one undo puts them all back.
 **/
class Transform final : public Command {
 public:
    /** One item, where it was before the change, and where it is after it. **/
    struct Change {
        boost::shared_ptr<scene::item::Item> item;
        v3d::type::Transform before;
        v3d::type::Transform after;
    };

    /**
     * @param mode what made the change, such as the manipulator, which is the name it reports
     **/
    Transform(const std::vector<Change>& changes, const std::string& mode);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    std::vector<Change> changes_;
    std::string mode_;
};

};  // namespace v3d::editor::command
