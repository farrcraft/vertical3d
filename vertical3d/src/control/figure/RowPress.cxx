/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RowPress.h"

#include <api/ui/Immediate.h>

#include <algorithm>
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

/**
 **/
bool RowPress::onIcon(v3d::ui::Immediate* ui, unsigned int depth) const {
    // the surface stands a gap after the row's right end. The icon follows the mark's place
    const float line = ui->dressing().lineHeight;
    const float left = row.min.x - ui->dressing().spacing - ui->rowWidth() + (line * static_cast<float>(depth + 1));
    const float right = left + std::min(ui->dressing().iconSize, line);
    const auto within = [&](const glm::vec2& at) { return at.x >= left && at.x < right && at.y >= row.min.y && at.y < row.max.y; };
    return within(row.pressAt) && within(row.cursor);
}

};  // namespace v3d::editor::control::figure
