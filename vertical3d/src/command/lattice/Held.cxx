/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <api/brep/Index.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/manipulator/LatticePart.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/Properties.h>

#include <cmath>
#include <optional>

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
std::optional<Keyed::Change> Held::finish(const manipulator::LatticePart& part) {
    scene::item::lattice::Cage was = before;
    after = before;
    bool moved = false;
    for (const v3d::brep::Index point : points) {
        glm::vec3 from = before.offset(point);
        glm::vec3 to = from;
        for (int axis = 0; axis < 3; axis++) {
            // what the lattice held is not compared, since a curve may have shown another number
            const float reached = part.shown.offset(point)[axis];
            if (std::abs(reached - shown.offset(point)[axis]) > TOLERANCE) {
                from[axis] = shown.offset(point)[axis];
                to[axis] = reached;
                moved = true;
            }
        }
        was.offset(point, from);
        after.offset(point, to);
    }
    lattice->cage(after);
    if (!moved) {
        return std::nullopt;
    }
    Keyed::Change change{ .item = lattice, .before = scene::pose(*lattice), .after = scene::pose(*lattice) };
    change.before.cage = was;
    return change;
}

};  // namespace v3d::editor::command::lattice
