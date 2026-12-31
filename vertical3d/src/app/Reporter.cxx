/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reporter.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Journal.h>

#include <expected>
#include <string>

namespace v3d::editor::app {

/**
 **/
Ran Reporter::report(const document::Outcome& outcome) const {
    const std::string& message = outcome ? outcome->message : outcome.error().reason;
    if (!message.empty()) {
        logger->get()->info("{}", message);
        if (notices) {
            notices->post({ .text = message, .done = outcome.has_value(), .undoable = outcome && outcome->undoable });
        }
        if (journal) {
            journal->add(outcome ? script::Journal::Kind::Done : script::Journal::Kind::Refused, message);
        }
    }
    if (outcome && journal) {
        for (const std::string& note : outcome->notes) {
            journal->add(script::Journal::Kind::Said, note);
        }
    }
    if (!outcome) {
        return std::unexpected(outcome.error());
    }
    return {};
}

/**
 **/
Ran Reporter::refuse(const std::string& message) const {
    return report(v3d::type::fail(message));
}

};  // namespace v3d::editor::app
