/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Corners.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>

#include <vector>

namespace v3d::editor::scene::exchange {

/**
 **/
std::vector<v3d::brep::Index> cornersOf(const v3d::brep::BRep& geometry) {
    std::vector<v3d::brep::Index> corners;
    for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
        // a face's loop runs clockwise seen from outside, so its corners are taken from its last
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(geometry, face);
        corners.insert(corners.end(), loop.rbegin(), loop.rend());
    }
    return corners;
}

};  // namespace v3d::editor::scene::exchange
