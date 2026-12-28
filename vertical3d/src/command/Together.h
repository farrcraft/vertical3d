/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * Several changes that are one in the history. They are made in their order and undone in the
 * reverse of it, so each can start from what those before it made.
 **/
class Together final : public Command {
 public:
    /**
     * @param name what the whole is called
     **/
    Together(const std::string& name, const std::vector<boost::shared_ptr<Command>>& parts);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    std::string name_;
    std::vector<boost::shared_ptr<Command>> parts_;
};

};  // namespace v3d::editor::command
