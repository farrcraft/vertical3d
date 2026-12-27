/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shown.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>

#include <optional>

namespace v3d::editor::view::weight {

/**
 **/
std::optional<v3d::brep::Index> Shown::of(const v3d::brep::BRep& mesh) const {
    std::optional<v3d::brep::Index> found = v3d::brep::weight::groupNamed(mesh, group);
    if (!found && mesh.groups().size() == 1) {
        found = 0;
    }
    return found;
}

};  // namespace v3d::editor::view::weight
