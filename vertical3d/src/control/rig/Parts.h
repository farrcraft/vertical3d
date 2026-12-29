/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Image.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <functional>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

/**
 * The rows the properties editor shows of a joint, of what a skin follows, and of a mesh's weights.
 **/
namespace v3d::editor::control::rig {

/**
 * What the rows act on.
 **/
struct Parts final {
    boost::shared_ptr<document::Document> document;
    std::function<void(const document::Outcome& outcome)> report;       /**< told what each change did **/
    std::function<void()> settle;                                       /**< ends the edit of the item's own values under way **/
    boost::shared_ptr<figure::LiveChange> live;                         /**< follows the widgets that are dragged **/
    boost::shared_ptr<view::weight::Shown> shown = boost::make_shared<view::weight::Shown>();   /**< which group the views show and a brush paints **/
    boost::shared_ptr<tool::WeightBrush> brush{};                       /**< whose settings are shown, and which holds the locks, or null for neither **/
    std::function<void(const std::string& command)> run{};              /**< runs a command by its name **/
    std::function<v3d::ui::Image(const std::string& source)> icons{};   /**< gives the image an icon's source resolves to **/
};

};  // namespace v3d::editor::control::rig
