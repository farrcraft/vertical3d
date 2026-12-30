/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Outcome.h"

#include <vertical3d/src/command/chain/Made.h>

#include <expected>

namespace v3d::editor::document {

Outcome Document::link(const command::chain::Made& made) {
    if (!made) {
        return std::unexpected(made.error());
    }
    if (!made->command) {
        return Done{ .message = made->said, .undoable = false };
    }
    // the change was made as it was worked out
    history_->push(made->command);
    return Done{ .message = made->said, .undoable = true };
}

};  // namespace v3d::editor::document
