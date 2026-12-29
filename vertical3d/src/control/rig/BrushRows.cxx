/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "BrushRows.h"

#include <api/brep/weight/brush/Brush.h>
#include <api/type/geometry/Plane.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/control/deform/Pick.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <array>
#include <cstddef>
#include <optional>
#include <string>

#include "Parts.h"

#include <glm/vec3.hpp>

namespace v3d::editor::control::rig {

namespace {

using figure::properties::Widgets;
using v3d::brep::weight::brush::Brush;

/**
 * The most groups a limit can name, since a list of more is as good as none.
 **/
constexpr int MOST = 64;

/**
 * The way each axis of the mesh runs, in the order the list of mirrors has them.
 **/
constexpr std::array<glm::vec3, 3> NORMALS{ glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F, 0.0F, 1.0F) };

/**
 * A mirror square to a direction, at an offset along it.
 **/
v3d::type::geometry::Plane across(const glm::vec3& normal, float offset) {
    v3d::type::geometry::Plane made;
    made.set(normal, offset);
    return made;
}

/**
 * The axis a mirror is most nearly square to.
 **/
std::size_t axisOf(const v3d::type::geometry::Plane& mirror) {
    const glm::vec3 normal = mirror.normal();
    if (normal.x != 0.0F) {
        return 0;
    }
    return normal.y != 0.0F ? 1 : 2;
}

};  // namespace

/**
 **/
BrushRows::BrushRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void BrushRows::draw(v3d::ui::Immediate* ui) const {
    bool on = parts_.brush->on();
    if (parts_.run && ui->checkbox("Paint Weights", &on)) {
        parts_.run(on ? "brush::on" : "transform::select");
    }
    const command::weight::Painting held = parts_.brush->painting();
    command::weight::Painting painting = held;
    shape(ui, &painting);
    mirror(ui, &painting);
    keeping(ui, &painting);
    if (painting.brush.check()) {
        parts_.brush->painting(painting);
    }
}

/**
 **/
void BrushRows::shape(v3d::ui::Immediate* ui, command::weight::Painting* painting) const {
    Brush& brush = painting->brush;
    if (const auto kind = deform::pick(ui, "Brush", { "Add", "Remove", "Replace", "Smooth" }, static_cast<std::size_t>(brush.kind))) {
        brush.kind = static_cast<Brush::Kind>(*kind);
    }
    if (brush.kind == Brush::Kind::Replace) {
        ui->sliderFloat("Weight", &brush.weight, 0.0F, 1.0F);
    }
    const Widgets::Look distance = Widgets::distance(scene::symbol(parts_.document->scene()->length()));
    ui->dragFloat("Radius", &brush.radius, distance.speed, { .labelColour = std::nullopt, .unit = distance.unit });
    ui->sliderFloat("Strength", &brush.strength, 0.0F, 1.0F);
    if (const auto falloff = deform::pick(ui, "Falloff", { "Smooth", "Linear", "Constant" }, static_cast<std::size_t>(brush.falloff))) {
        brush.falloff = static_cast<Brush::Falloff>(*falloff);
    }
    ui->checkbox("Through the Mesh", &brush.through);
}

/**
 **/
void BrushRows::mirror(v3d::ui::Immediate* ui, command::weight::Painting* painting) {
    const float offset = painting->mirror ? painting->mirror->distance() : 0.0F;
    if (const auto picked = deform::pick(ui, "Mirror", { "None", "X", "Y", "Z" }, painting->mirror ? axisOf(*painting->mirror) + 1 : 0)) {
        painting->mirror = *picked == 0 ? std::nullopt : std::optional(across(NORMALS.at(*picked - 1), offset));
    }
    float moved = offset;
    if (painting->mirror && ui->dragFloat("Mirror Offset", &moved, Widgets::Look::FINE)) {
        painting->mirror = across(painting->mirror->normal(), moved);
    }
}

/**
 **/
void BrushRows::keeping(v3d::ui::Immediate* ui, command::weight::Painting* painting) {
    bool limited = painting->limit.has_value();
    if (ui->checkbox("Limit Groups", &limited)) {
        painting->limit = limited ? std::optional(static_cast<std::size_t>(view::weight::Shown::LIMIT)) : std::nullopt;
    }
    if (painting->limit) {
        int most = static_cast<int>(*painting->limit);
        if (ui->dragInt("Groups to a Point", &most, 1, MOST)) {
            painting->limit = static_cast<std::size_t>(most);
        }
    }
    ui->checkbox("Normalize", &painting->whole);
}

};  // namespace v3d::editor::control::rig
