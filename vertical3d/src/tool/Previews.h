/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/ViewPort.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::tool {

/**
 * The tools whose next press the views show. Any of them may be null.
 **/
struct Previews final {
    boost::shared_ptr<const WeightBrush> brush;
    boost::shared_ptr<const JointDraw> joints;
    boost::shared_ptr<const MeshEdit> mesh;

    /**
     * Draw what the tools show in a view, over the scene. The view the cursor is in draws the
     * brush's reach. Every view draws the joint a click would make, and the point or the edge a
     * press would act on.
     **/
    void draw(const view::ViewPort& view, v3d::render::realtime::canvas::Line* canvas) const;
};

};  // namespace v3d::editor::tool
