/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/control/chrome/Notices.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Journal.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * Where a command says what it did: the log, a notice at the foot of the active area, and the
 * journal the console lists. The notices and the journal may be missing, and what is said then
 * goes to the log alone.
 **/
struct Reporter final {
    /**
     * Log what an operation said, show it as a notice, and list it in the journal with its notes.
     * @return nothing, or why it refused, for a command to return
     **/
    Ran report(const document::Outcome& outcome) const;

    /**
     * Log something the user asked for that could not be done, and show it as a notice.
     * @return the refusal, for a command to return
     **/
    Ran refuse(const std::string& message) const;

    boost::shared_ptr<v3d::log::Logger> logger;
    boost::shared_ptr<control::chrome::Notices> notices;
    boost::shared_ptr<script::Journal> journal;
};

};  // namespace v3d::editor::app
