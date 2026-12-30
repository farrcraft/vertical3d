/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Steps.h"

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Together.h>

#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 **/
Steps::~Steps() {
    for (const boost::shared_ptr<Command>& each : std::views::reverse(made_)) {
        each->undo();
    }
}

/**
 **/
void Steps::make(const boost::shared_ptr<Command>& command) {
    command->redo();
    made_.push_back(command);
}

/**
 **/
boost::shared_ptr<Command> Steps::keep(const std::string& name) {
    return boost::make_shared<Together>(name, std::exchange(made_, {}));
}

};  // namespace v3d::editor::command::chain
