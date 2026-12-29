/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <vector>

#include "Row.h"

namespace v3d::editor::control::figure::order {

/**
 * The rows of a figure's slots, the front of the draw order first.
 *
 * @param order the draw order. A slot the figure does not have is left out
 * @param posed the figure as the views show it, whose parts say where a polygon starts and ends to
 *        clip. Null for a figure they do not show, and then no row tells of a clip
 **/
std::vector<Row> rows(const scene::Scene& scene, const scene::item::flat::Figure& figure, const command::figure::order::Order& order,
    const view::figure::Posed* posed);

};  // namespace v3d::editor::control::figure::order
