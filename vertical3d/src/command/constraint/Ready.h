/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::constraint {

/**
 * A change to put in the history, which is not made yet.
 **/
struct Ready final {
    boost::shared_ptr<Command> command;
    std::string said;   /**< what it does, in words **/
};

};  // namespace v3d::editor::command::constraint
