/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/curve/Curve.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <set>

#include "Grip.h"
#include "Spot.h"

#include <glm/vec2.hpp>

namespace v3d::editor::scene::item::flat::outline {

/*
 * A figure's points are those of its meshes, clips, bounding boxes, points and paths. They are
 * numbered from zero across the attachments in their order, whichever of them the slots show. A
 * mesh, a clip and a box number their points as their geometry numbers its vertices. A linked mesh
 * has none of its own, since it shows its source's. A point has two handle numbers, twice its own
 * for the left and one more for the right, and only those of a path's point name a handle.
 */

/**
 * Where a control goes, in the space of the attachment's points.
 *
 * @param control which control it is: the vertex of a mesh, a clip or a box, 0 for a point, or an
 *        index into the influences of a path
 **/
using Moved = std::function<glm::vec2(std::size_t control, const glm::vec2& point)>;

/**
 * @return how many points an attachment has that are numbered, which is none for a region or a
 *         linked mesh
 **/
std::size_t pointCount(const Attachment& attachment);

/**
 * @return the number of an attachment's first point, whether or not it has one
 **/
v3d::brep::Index firstPoint(const Setup& setup, std::size_t attachment);

/**
 * @return the point a number names, or nothing when the figure has no such point
 **/
std::optional<Spot> pointAt(const Setup& setup, v3d::brep::Index part);

/**
 * @return the handle a number names, or nothing when it names no point of a path
 **/
std::optional<Grip> handleAt(const Setup& setup, v3d::brep::Index part);

/**
 * @return whether each number names the same point of the same attachment in both setups
 **/
bool sameNumbers(const Setup& one, const Setup& other);

/**
 * Where a control is, in the space of the attachment's points.
 * @param control one that Moved numbers and the attachment has
 **/
glm::vec2 controlOf(const Attachment& attachment, std::size_t control);

/**
 * Move some points of any kind that has them. A path's point takes its handles with it, and a point
 * its direction. A geometry is copied before it changes, and keeps its faces. A move that is not to
 * somewhere finite leaves what it moves where it is.
 *
 * @param points indices into the attachment's points
 **/
void movePoints(Attachment* attachment, const std::set<std::size_t>& points, const Moved& moved);

/**
 * Move one handle of a path's point as curve::moveHandle() does.
 **/
void moveHandle(Attachment* attachment, std::size_t point, v3d::curve::Side side, const Moved& moved);

/**
 * Move every point of an attachment. A region has none.
 **/
void moveAll(Attachment* attachment, const Moved& moved);

};  // namespace v3d::editor::scene::item::flat::outline
