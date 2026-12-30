/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <api/brep/Index.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/manipulator/LatticePart.h>
#include <vertical3d/src/scene/Properties.h>

#include <cmath>

#include <glm/vec3.hpp>

namespace v3d::editor::command::lattice {

namespace {

/**
 * How far apart in the lattice's own space two numbers may be and still be the same. A point is
 * moved through the lattice's matrix and back, which changes the last bits of it.
 **/
constexpr float TOLERANCE = 1e-5F;

};  // namespace

/**
 **/
Held Held::of(const manipulator::LatticePart& part) {
    return { .lattice = part.lattice, .points = part.points, .shown = part.shown, .before = part.lattice->cage(), .after = part.lattice->cage() };
}

/**
 **/
bool Held::finish() {
    after = lattice->cage();
    bool moved = false;
    for (const v3d::brep::Index point : points) {
        glm::vec3 offset = after.offset(point);
        for (int axis = 0; axis < 3; axis++) {
            if (std::abs(offset[axis] - shown.offset(point)[axis]) > TOLERANCE) {
                moved = true;
            } else {
                offset[axis] = before.offset(point)[axis];
            }
        }
        after.offset(point, offset);
    }
    lattice->cage(after);
    return moved;
}

/**
 **/
Keyed::Change Held::keyed() const {
    scene::Pose now = scene::pose(*lattice);
    now.cage = after;
    scene::Pose was = now;
    for (const v3d::brep::Index point : points) {
        glm::vec3 offset = after.offset(point);
        for (int axis = 0; axis < 3; axis++) {
            // a number a curve drives has changed only if it left where the curve put it
            if (offset[axis] != before.offset(point)[axis]) {
                offset[axis] = shown.offset(point)[axis];
            }
        }
        was.cage->offset(point, offset);
    }
    return { .item = lattice, .before = was, .after = now };
}

};  // namespace v3d::editor::command::lattice
