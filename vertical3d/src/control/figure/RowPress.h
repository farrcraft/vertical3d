/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>

#include <string>

namespace v3d::editor::control::figure {

/**
 * The press a row of a tree holds, for a panel whose rows are dragged or tell their icons apart.
 **/
struct RowPress final {
    /**
     * How far a press has to go before it drags the row, in pixels along either axis.
     **/
    static constexpr float SLACK = 4.0F;

    v3d::ui::Immediate::Surface row;    /**< the row's top and bottom, and the press on it. It has no width **/
    bool dragged = false;               /**< whether the row is held and the cursor is past the slack **/

    /**
     * Read the press on the row that was just drawn, under the same ids.
     * @param label the label the row was drawn with
     **/
    static RowPress of(v3d::ui::Immediate* ui, const std::string& label);

    /**
     * @param depth the depth the row was drawn at
     * @return whether the press went down on the row's icon, and the cursor is on it
     **/
    bool onIcon(v3d::ui::Immediate* ui, unsigned int depth) const;
};

};  // namespace v3d::editor::control::figure
