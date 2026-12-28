/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Together.h"

#include <ranges>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Together::Together(const std::string& name, const std::vector<boost::shared_ptr<Command>>& parts) :
    name_(name),
    parts_(parts) {
}

/**
 **/
void Together::undo() {
    for (const boost::shared_ptr<Command>& part : std::views::reverse(parts_)) {
        part->undo();
    }
}

/**
 **/
void Together::redo() {
    for (const boost::shared_ptr<Command>& part : parts_) {
        part->redo();
    }
}

/**
 **/
std::string Together::name() const {
    return name_;
}

};  // namespace v3d::editor::command
