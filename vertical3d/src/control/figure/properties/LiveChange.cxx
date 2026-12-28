/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LiveChange.h"

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>

#include <cstddef>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::properties {

/**
 **/
LiveChange::LiveChange(const boost::shared_ptr<document::Document>& document, const Report& report) :
    document_(document),
    report_(report) {
}

/**
 **/
std::optional<LiveChange::Step> LiveChange::stepOf(const command::figure::Change::Subject& subject, const command::figure::Change::Made& made) {
    if (!made) {
        return std::nullopt;
    }
    return Step{ .command = *made, .item = subject.figure, .said = (*made)->said(), .empty = (*made)->empty() };
}

/**
 **/
void LiveChange::begin(std::size_t editor) noexcept {
    editor_ = editor;
    if (pending_ && pending_->editor == editor) {
        pending_->drawn = false;
    }
}

/**
 **/
void LiveChange::end() {
    if (pending_ && pending_->editor == editor_ && !pending_->drawn) {
        finish();
    }
}

/**
 **/
bool LiveChange::stands() const {
    return pending_ && pending_->clears == document_->history()->clears() && pending_->revision == pending_->step.item->revision();
}

/**
 **/
void LiveChange::follow(const std::string& field, const Did& did, const Make& make) {
    const bool own = pending_ && pending_->editor == editor_ && pending_->field == field;
    if (own) {
        pending_->drawn = true;
    }
    if (did.changed) {
        if (!own) {
            finish();
        } else if (!stands()) {
            pending_.reset();
        }
        if (pending_) {
            pending_->step.command->undo();
        }
        const std::optional<Step> step = make();
        if (step) {
            pending_ = Pending{ .editor = editor_, .field = field, .step = *step, .clears = document_->history()->clears() };
        }
        // a value that is not valid leaves the last one that was
        if (pending_) {
            pending_->step.command->redo();
            pending_->revision = pending_->step.item->revision();
        }
    }
    if (did.finished && pending_ && pending_->editor == editor_ && pending_->field == field) {
        finish();
    }
}

/**
 **/
void LiveChange::finish() {
    if (pending_ && stands() && !pending_->step.empty) {
        document_->history()->push(pending_->step.command);
        report_(document::Done{ .message = pending_->step.said, .undoable = true });
    }
    pending_.reset();
}

/**
 **/
void LiveChange::forget(std::size_t editor) {
    if (pending_ && pending_->editor == editor) {
        finish();
    }
}

};  // namespace v3d::editor::control::figure::properties
