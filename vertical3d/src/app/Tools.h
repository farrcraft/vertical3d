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
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/tool/MeshSettings.h>
#include <vertical3d/src/tool/Previews.h>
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
 * The tools a command drives: the camera's, the select tool, the transform tool, the brush that
 * paints weights, the tool that draws joints and the one that edits a figure's meshes. The figures
 * they pick from are here too, and so are which weights the views show and how meshes are edited.
 *
 * The brush, the tool that draws joints and the one that edits meshes each take every press while
 * they are on, so one of them at most is on.
 **/
struct Tools final {
    /**
     * Told why a tool did not do what it was asked.
     **/
    using Refuse = std::function<void(const std::string& reason)>;

    /**
     * Make the tools that work on a document.
     * @return what one button drives them through. With a camera move held or latched, a drag
     *         drives a camera. Otherwise the brush, the tool that draws joints or the one that
     *         edits meshes takes the press while it is on. After them comes a handle of the
     *         selection under the cursor, and a press none of them took picks
     **/
    boost::shared_ptr<tool::Router> make(const boost::shared_ptr<document::Document>& document, const boost::shared_ptr<v3d::log::Logger>& logger,
        const Refuse& refuse);

    /**
     * Turn the brush on, in place of a manipulator, of the other tools and of a latched camera
     * move.
     **/
    void paint() const;

    /**
     * Turn the tool that draws joints on, in place of a manipulator, of the other tools and of a
     * latched camera move.
     **/
    void drawJoints() const;

    /**
     * Turn the tool that edits a figure's meshes on, in place of a manipulator, of the other tools
     * and of a latched camera move. The points are what is then selected and shown.
     * @param mode what a press does
     **/
    void editMesh(tool::MeshEdit::Mode mode) const;

    /**
     * Choose the transform tool's mode, in place of the other tools and of a latched camera move.
     **/
    void transformMode(tool::Transform::Mode mode) const;

    /**
     * @return whether a press is left to the transform tool and the select tool, which it is while
     *         no other tool is on
     **/
    bool selecting() const;

    /**
     * Drop the stroke of the brush that is drawn, or go one step back in drawing joints or in
     * editing a mesh.
     * @return whether there was any of them to do
     **/
    bool escape() const;

    /**
     * Have the tools that show their next press follow the cursor. Called once a frame, before the
     * frame is drawn.
     **/
    void update() const;

    /**
     * Drop what a drag of any of the tools has under way. Called before the document is replaced,
     * since a drag holds the mesh it began on.
     **/
    void cancel() const;

    /**
     * Choose what a click selects, for the select tool and the transform tool together. The tool
     * that edits meshes is turned off by one that shows none of their points and edges.
     **/
    void selectMask(selection::SelectMask mask) const;

    /**
     * @return the tools whose next press the views show
     **/
    tool::Previews previews() const;

    boost::shared_ptr<tool::CameraControl> camera;
    boost::shared_ptr<tool::Select> select;
    boost::shared_ptr<tool::Transform> transform;
    boost::shared_ptr<tool::WeightBrush> brush;
    boost::shared_ptr<tool::JointDraw> joints;
    boost::shared_ptr<tool::MeshEdit> mesh;
    // the figures as the views show them, which the select tool picks the parts of
    boost::shared_ptr<view::figure::Figures> figures;
    // the slots of the figures that a click chooses, in a view or in the outliner
    boost::shared_ptr<selection::ChosenSlots> slots = boost::make_shared<selection::ChosenSlots>();
    // the weights the views show, whose group is also the one a brush paints
    boost::shared_ptr<view::weight::Shown> weights = boost::make_shared<view::weight::Shown>();
    // how a figure's meshes are edited, which the menus and the properties editor change
    boost::shared_ptr<tool::MeshSettings> meshSettings = boost::make_shared<tool::MeshSettings>();
};

};  // namespace v3d::editor::app
