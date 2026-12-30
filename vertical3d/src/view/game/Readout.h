/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/paint/Type.h>
#include <vertical3d/src/scene/game/Difference.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/view/ViewPort.h>

#include <string>
#include <vector>

#include <glm/vec4.hpp>

/**
 * What a view that shows skins as a game does says of them.
 **/
namespace v3d::editor::view::game {

/**
 * How the readout is drawn.
 **/
struct Look final {
    glm::vec4 plate{ 0.0F };    /**< behind the text **/
    glm::vec4 text{ 1.0F };
    float padding = 0.0F;       /**< between the text and the plate's edge, and the plate and the view's, in pixels **/
    float radius = 0.0F;        /**< of the plate's corners **/
    float top = 0.0F;           /**< how much of the top of the view the area's header covers **/
    float right = 0.0F;         /**< how much of the right of the view is left for its gizmo **/
};

/**
 * What the readout says, a line each: how far the greatest difference is and which mesh it is on,
 * and how many meshes a game's joints have no bind for.
 *
 * @param unit the unit the scene measures in
 **/
std::vector<std::string> lines(const scene::game::Difference& difference, scene::Length unit);

/**
 * Draw the readout in the top left corner of a view that shows skins as a game does, under the
 * area's header, in window pixels. Any other view gets none. A line too long for the view is
 * broken into rows.
 **/
void draw(v3d::render::realtime::canvas::Canvas* canvas, const ViewPort& view, const std::vector<std::string>& lines, const Look& look,
    const v3d::ui::paint::Type& type);

};  // namespace v3d::editor::view::game
