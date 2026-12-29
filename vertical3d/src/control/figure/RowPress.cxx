/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RowPress.h"

#include <api/ui/Immediate.h>

#include <string>

#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::control::figure {

/**
 **/
RowPress RowPress::of(v3d::ui::Immediate* ui, const std::string& label) {
    // a surface with the row's label is the row to the cursor, so it tells of the press the row
    // holds. The row leaves it no width, and it takes no place of its own
    ui->sameLine();
    RowPress press{ .row = ui->surface(label, ui->dressing().lineHeight) };
    const glm::vec2 moved = glm::abs(press.row.cursor - press.row.pressAt);
    press.dragged = press.row.held && (moved.x > SLACK || moved.y > SLACK);
    return press;
}

};  // namespace v3d::editor::control::figure
