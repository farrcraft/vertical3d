/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Loose.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>

#include <algorithm>
#include <vector>

namespace v3d::editor::command::skin {

/**
 **/
std::vector<v3d::brep::Index> loose(const v3d::brep::BRep& geometry, const std::vector<v3d::brep::Index>& groups) {
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    const auto follows = [&groups](const v3d::brep::weight::Influence& each) { return std::ranges::find(groups, each.group) != groups.end(); };
    std::vector<v3d::brep::Index> found;
    for (v3d::brep::Index id = 0; id < geometry.vertexCount(); id++) {
        if (weights == nullptr || std::ranges::none_of((*weights)[id], follows)) {
            found.push_back(id);
        }
    }
    return found;
}

};  // namespace v3d::editor::command::skin
