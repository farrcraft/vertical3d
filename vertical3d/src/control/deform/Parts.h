/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>

#include <functional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::deform {

/**
 * What the rows of deformers and of a lattice act on.
 **/
struct Parts final {
    boost::shared_ptr<document::Document> document;
    std::function<void(const document::Outcome& outcome)> report;   /**< told what each change did **/
    std::function<void()> settle;                                   /**< records the edit of a number under way, before another change is made **/
};

/**
 * Draws numbers of the item shown, by the paths a curve drives them by, and writes what is dragged
 * or typed into them.
 **/
using Numbers = std::function<void(const std::vector<std::string>& paths)>;

};  // namespace v3d::editor::control::deform
