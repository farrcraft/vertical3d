/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

namespace v3d::editor::document {

/**
 * What an operation that did what it was asked says, for whoever asked for it to say.
 **/
struct Done final {
    std::string message;    /**< what to tell the user **/
    bool undoable = false;  /**< whether it is a change undo takes back **/
    /** What it could not do as asked, a line for each, for the console to list. **/
    std::vector<std::string> notes = {};
};

/**
 * What an operation did, or why it refused. A refusal's reason is what to tell the user.
 **/
using Outcome = std::expected<Done, v3d::type::Failure>;

};  // namespace v3d::editor::document
