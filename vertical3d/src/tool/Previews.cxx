/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Previews.h"

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/tool/MeshEdit.h>
#include <vertical3d/src/view/bone/Figure.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>
#include <vertical3d/src/view/WireframeVisitor.h>

#include <optional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::tool {

/**
 **/
void Previews::draw(const view::ViewPort& view, v3d::render::realtime::canvas::Line* canvas) const {
    if (const std::optional<view::weight::Cursor> cursor = brush ? brush->cursor(view) : std::nullopt) {
        view::weight::draw(*cursor, canvas);
    }
    const std::vector<view::bone::Figure> drawn = joints ? joints->preview() : std::vector<view::bone::Figure>();
    for (const view::bone::Figure& figure : drawn) {
        view::bone::draw(figure, view::WireframeVisitor::selection, canvas);
    }
    if (const std::optional<MeshEdit::Mark> mark = mesh ? mesh->mark() : std::nullopt) {
        if (mark->from) {
            canvas->line(*mark->from, mark->place, view::WireframeVisitor::selection);
        }
        canvas->box(mark->place - glm::vec3(mark->size), mark->place + glm::vec3(mark->size), view::WireframeVisitor::selection);
    }
}

};  // namespace v3d::editor::tool
