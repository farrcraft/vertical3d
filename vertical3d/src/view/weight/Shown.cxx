/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shown.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/ViewPort.h>

#include <optional>

namespace v3d::editor::view::weight {

namespace {

/**
 * Whether a view is to show weights, of whatever it draws.
 **/
bool asked(const ViewPort& view, bool brushing) {
    return view.visible().weights || (brushing && view.display().shading != Shading::Rendered);
}

};  // namespace

/**
 **/
std::optional<v3d::brep::Index> Shown::of(const v3d::brep::BRep& mesh) const {
    std::optional<v3d::brep::Index> found = v3d::brep::weight::groupNamed(mesh, group);
    if (!found && mesh.groups().size() == 1) {
        found = 0;
    }
    return found;
}

/**
 **/
std::optional<v3d::brep::Index> Shown::ofFigure(const v3d::brep::BRep& mesh) const {
    return group.empty() ? of(mesh) : v3d::brep::weight::groupNamed(mesh, group);
}

/**
 **/
bool Shown::in(const ViewPort& view) const {
    return view.visible().meshes && asked(view, brushing);
}

/**
 **/
bool Shown::inFigures(const ViewPort& view) const {
    return view.visible().figures && asked(view, brushing);
}

};  // namespace v3d::editor::view::weight
