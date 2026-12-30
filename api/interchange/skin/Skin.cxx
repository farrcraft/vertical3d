/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skin.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>

#include <algorithm>
#include <cstddef>
#include <set>

namespace v3d::interchange::skin {

bool fits(const Skin& skin, const Mesh& mesh, std::size_t nodes) {
    std::set<std::size_t> met;
    for (const Skin::Joint& joint : skin.joints) {
        if (joint.node >= nodes || !met.insert(joint.node).second) {
            return false;
        }
    }
    if (skin.joints.empty() || mesh.influences.size() != mesh.points.size()) {
        return false;
    }
    return std::ranges::all_of(mesh.influences, [&skin](const mesh::Influences& influences) {
        return std::ranges::all_of(influences, [&skin](const mesh::Influence& influence) { return influence.joint < skin.joints.size(); });
    });
}

};  // namespace v3d::interchange::skin
