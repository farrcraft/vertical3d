/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/Command.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::chain {

/**
 * Several changes made one after another, each worked out from what those before it left, that are
 * one change in the history.
 *
 * A change that is refused half way lets its Steps go, and that takes back what was made.
 **/
class Steps final {
 public:
    Steps() = default;
    ~Steps();

    Steps(const Steps&) = delete;
    Steps& operator=(const Steps&) = delete;

    /**
     * Make a change.
     **/
    void make(const boost::shared_ptr<Command>& command);

    /**
     * Keep what was made.
     * @param name what the whole is called
     * @return the whole, already made
     **/
    boost::shared_ptr<Command> keep(const std::string& name);

 private:
    std::vector<boost::shared_ptr<Command>> made_;
};

};  // namespace v3d::editor::command::chain
