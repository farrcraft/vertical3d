/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/brep/Index.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/view/ViewPort.h>

#include <optional>
#include <utility>
#include <vector>

#include "Bent.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

/*
 * The points and the edges of the meshes a figure shows, on the figure's plane, where the joints
 * bend them to. They are those of what stands on a selected joint, or of everything while the
 * figure itself is selected. Those of a linked mesh have the numbers of its source's, where the
 * linked mesh is.
 */
namespace v3d::editor::view::figure {

struct Posed;

/**
 * An edge of a mesh, as a view draws it.
 **/
struct Wire final {
    v3d::brep::Index part = 0;      /**< its number among the figure's edges **/
    glm::vec3 from{ 0.0F };
    glm::vec3 to{ 0.0F };
    bool fixed = false;             /**< whether an artist set it, so that no triangle crosses it **/
};

/**
 * The colour of a fixed edge that is not selected.
 **/
constexpr glm::vec4 FIXED_EDGE{ 0.90F, 0.30F, 0.82F, 1.0F };

/**
 * Whether a view draws the edges of the meshes. It does under the Vertex and Edge masks, while it
 * shows figures.
 **/
bool showsWires(const ViewPort::Visible& visible) noexcept;

/**
 * A part's mesh where the joints bend it, whether or not its points can be picked.
 *
 * @param part one of the figure's parts
 * @return the mesh, or nothing for a part that is no mesh
 **/
std::optional<Bent> bentOf(const Posed& posed, const v3d::animation::rig::Part& part);

/**
 * The meshes a figure shows whose points can be picked, the back one first.
 **/
std::vector<Bent> meshesOf(const Posed& posed);

/**
 * The points of the meshes that can be picked, each with its number, the back mesh first.
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> meshPoints(const Posed& posed);

/**
 * The edges of the meshes that can be picked, the back mesh first.
 **/
std::vector<Wire> meshEdges(const Posed& posed);

/**
 * Draw the edges of the meshes where showsWires() has a view show them, and a box at each of their
 * points under the Vertex mask.
 *
 * @param components which points and edges are selected
 **/
void drawMeshes(const Posed& posed, const ViewPort::Visible& visible, const scene::item::Components& components, v3d::render::realtime::canvas::Line* canvas);

};  // namespace v3d::editor::view::figure
