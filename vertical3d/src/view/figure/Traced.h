/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/brep/Index.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstddef>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

struct Posed;

/**
 * Where a clip, a bounding box, a point or a path that a slot shows stands.
 **/
struct Traced final {
    std::size_t attachment = 0;     /**< an index into the figure's attachments **/
    std::size_t slot = 0;           /**< an index into its slots **/

    /**
     * As rig::outline() gives it, in the figure's plane. A clip is as a bounding box of its points.
     **/
    v3d::animation::rig::Outline at{};
};

/**
 * The colour of an outline that is not selected.
 **/
constexpr glm::vec4 OUTLINE{ 0.42F, 0.86F, 0.66F, 1.0F };

/**
 * Every clip, bounding box, point and path that the slots of a rig show in a pose, in the setup
 * draw order.
 *
 * @param skin the skin worn, an index into the rig's
 **/
std::vector<Traced> traced(const v3d::animation::rig::Rig& rig, const v3d::animation::rig::Pose& pose, std::size_t skin);

/**
 * The points or the handles that can be picked in a view of a figure, each with its number, on the
 * figure's plane. They are those of what stands on a selected joint, or of everything while the
 * figure itself is selected. The points of the meshes come first.
 *
 * @param kind Vertex for the points or Handle for the handles of the paths. Any other kind has none
 * @param visible what the view draws, which has no point or handle that it does not show
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> partsOf(const Posed& posed, scene::item::Component kind, const ViewPort::Visible& visible);

/**
 * Draw what the slots show that has no image, and the meshes as drawMeshes() does. A clip and a
 * bounding box are their polygon, a path is its curve, and a point is a cross with an arrow the way
 * it points.
 *
 * What is on a selected joint, or in a selected figure, is drawn in the selection's colour. Where
 * the view shows control points, it has a box at each of its points, and a path has a line to each
 * handle where the view shows handles.
 *
 * @param toward moves the lines toward the eye, so that the parts do not cover them
 * @param components which points and handles are selected
 **/
void trace(const std::vector<Posed>& figures, const glm::mat4& toward, const ViewPort::Visible& visible, const scene::item::Components& components,
    v3d::render::realtime::canvas::Line* canvas);

};  // namespace v3d::editor::view::figure
