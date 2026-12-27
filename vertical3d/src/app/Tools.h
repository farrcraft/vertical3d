/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The tools a command drives: the camera's, the select tool and the transform tool. The figures
 * they pick from are here too, and so is which weights the views show.
 **/
struct Tools final {
    /**
     * Choose what a click selects, for the select tool and the transform tool together.
     **/
    void selectMask(selection::SelectMask mask) const;

    boost::shared_ptr<tool::CameraControl> camera;
    boost::shared_ptr<tool::Select> select;
    boost::shared_ptr<tool::Transform> transform;
    // the figures as the views show them, which the select tool picks the parts of
    boost::shared_ptr<view::figure::Figures> figures;
    // the weights the views show, whose group is also the one a brush paints
    boost::shared_ptr<view::weight::Shown> weights = boost::make_shared<view::weight::Shown>();
};

};  // namespace v3d::editor::app
