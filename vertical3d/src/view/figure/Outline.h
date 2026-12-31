/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/view/ViewPort.h>

#include <vector>

#include "Posed.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

/**
 * Draw the outline of each part that is selected: the parts on a selected joint, and every part of
 * a selected figure. A part that another covers is outlined whole. What has no image has no part,
 * and trace() draws it. A mesh whose edges trace() draws is left out, since an outline of it would
 * look like selected edges.
 *
 * @param toward moves the outline toward the eye, so that the parts do not cover it
 * @param visible what the view draws, which is nothing here for one that shows no figures
 **/
void outline(const std::vector<Posed>& figures, const glm::mat4& toward, const ViewPort::Visible& visible, const glm::vec4& colour,
    v3d::render::realtime::canvas::Line* canvas);

};  // namespace v3d::editor::view::figure
