/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 * A change to some joints, which is already made, and what it did.
 **/
struct Change final {
    boost::shared_ptr<Command> command;     /**< the change to put in the history, or null when nothing changed **/
    std::string said;                       /**< what it did, in words, or why it changed nothing **/
};

/**
 * A change that is already made, or why nothing was changed.
 **/
using Made = std::expected<Change, v3d::type::Failure>;

};  // namespace v3d::editor::command::chain
