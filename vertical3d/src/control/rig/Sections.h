/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <functional>
#include <string>

#include "BrushRows.h"
#include "GroupRows.h"
#include "JointRows.h"
#include "Parts.h"
#include "PointRows.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

/**
 * What the properties editor shows of a joint and of a mesh's weights, each part under a heading.
 *
 * Every change to the scene is one of the document's operations, and a drag is one change when it
 * ends.
 **/
class Sections final {
 public:
    /**
     * Draws a heading that folds, and says whether to draw what is under it.
     **/
    using Heading = std::function<bool(const std::string& title)>;

    explicit Sections(const deform::Parts& editor);

    /**
     * Share which weights the views show, the brush that paints them, what runs a command and what
     * gives an icon. What the editor gave stays as it was.
     **/
    void share(const Parts& shared);

    /**
     * @return what the rows act on
     **/
    const Parts& parts() const noexcept;

    /**
     * Start and end the drawing of an editor, whether or not it shows anything of these.
     **/
    void begin(std::size_t editor);
    void end();

    /**
     * Draw what a 3D joint has beside its placement, and nothing for any other item.
     **/
    void own(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Heading& heading);

    /**
     * Draw a mesh's weight groups, the weights of its selected points, and the brush.
     * @param target the mesh item, or a figure's mesh that is linked to no other
     **/
    void weights(v3d::ui::Immediate* ui, const command::weight::Target& target, const Heading& heading);

    /**
     * Record the change under way in an editor that is closing.
     **/
    void forget(std::size_t editor);

 private:
    Parts parts_;
    JointRows joint_;
    GroupRows groups_;
    PointRows points_;
    BrushRows brush_;
};

};  // namespace v3d::editor::control::rig
