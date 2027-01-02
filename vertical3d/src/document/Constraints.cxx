/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Outcome.h"

#include <vertical3d/src/command/constraint/Change.h>

#include <expected>

namespace v3d::editor::document {

Outcome Document::constrain(const command::constraint::Change::Made& made) {
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Done{ .message = (*made)->said(), .undoable = false };
    }
    return commit(*made, (*made)->said());
}

};  // namespace v3d::editor::document
