/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/tool/MeshSettings.h>

#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The rows the properties editor shows of a cut-out figure: of the figure, of a 2D joint, of a slot
 * and of what a slot shows.
 **/
namespace v3d::editor::control::figure::properties {

/**
 * What the rows act on.
 **/
struct Parts final {
    boost::shared_ptr<document::Document> document;
    std::function<void(const document::Outcome& outcome)> report;   /**< told what each change did **/
    boost::shared_ptr<LiveChange> live;                             /**< follows the widgets that are dragged **/
    std::function<void(const std::string& command)> run{};          /**< runs a command by its name **/
    boost::shared_ptr<tool::MeshSettings> meshes{};                 /**< how a mesh is traced and edited **/
};

};  // namespace v3d::editor::control::figure::properties
