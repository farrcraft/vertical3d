/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <functional>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The tools a command drives: the camera's, the select tool, the transform tool and the brush that
 * paints weights. The figures they pick from are here too, and so is which weights the views show.
 **/
struct Tools final {
    /**
     * Told why a tool did not do what it was asked.
     **/
    using Refuse = std::function<void(const std::string& reason)>;

    /**
     * Make the tools that work on a document.
     * @return what one button drives them through. With a camera move held or latched, a drag
     *         drives a camera. Otherwise the brush takes the press while it is on, then a handle of
     *         the selection under the cursor, and a press none of them took picks
     **/
    boost::shared_ptr<tool::Router> make(const boost::shared_ptr<document::Document>& document, const boost::shared_ptr<v3d::log::Logger>& logger,
        const Refuse& refuse);

    /**
     * Turn the brush on, in place of a manipulator and of a latched camera move.
     **/
    void paint() const;

    /**
     * Drop what a drag of the transform tool or the brush has under way. Called before the document
     * is replaced, since a drag holds the mesh it began on.
     **/
    void cancel() const;

    /**
     * Choose what a click selects, for the select tool and the transform tool together.
     **/
    void selectMask(selection::SelectMask mask) const;

    boost::shared_ptr<tool::CameraControl> camera;
    boost::shared_ptr<tool::Select> select;
    boost::shared_ptr<tool::Transform> transform;
    boost::shared_ptr<tool::WeightBrush> brush;
    // the figures as the views show them, which the select tool picks the parts of
    boost::shared_ptr<view::figure::Figures> figures;
    // the slots of the figures that a click chooses, in a view or in the outliner
    boost::shared_ptr<selection::ChosenSlots> slots = boost::make_shared<selection::ChosenSlots>();
    // the weights the views show, whose group is also the one a brush paints
    boost::shared_ptr<view::weight::Shown> weights = boost::make_shared<view::weight::Shown>();
};

};  // namespace v3d::editor::app
