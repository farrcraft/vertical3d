/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/command/constraint/Make.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/script/Arguments.h>

#include <expected>
#include <functional>
#include <string>

#include <boost/shared_ptr.hpp>

/**
 * The commands that change what makes items follow others.
 **/
namespace v3d::editor::app::constraint {

/**
 * The commands that change the scene's constraints. They make one of each kind, take one out,
 * rename it, switch it on or off, move it in the order they are solved, or set its numbers and what
 * it joins. One puts them all in order.
 *
 * What makes one is given the items to pose and the target they follow, or takes them from the
 * selection, whose last item in the scene's order is the target. What changes one is given its
 * name, or takes the only one that poses a selected item. Each then fills its parameters.
 **/
class ConstraintCommands final {
 public:
    /**
     * What the commands act on. The document is read when a command runs, so it may be made after
     * the commands are registered.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<document::Document>& document;
    };

    explicit ConstraintCommands(const Parts& parts);

    /**
     * Register the commands.
     **/
    void registerCommands(CommandTable* table) const;

 private:
    using Subject = command::constraint::Change::Subject;

    /**
     * What a command does to the constraint it is given.
     **/
    using Change = std::function<document::Outcome(const Subject& subject)>;

    /**
     * Register a command that has items follow another.
     **/
    void make(CommandTable* table, const std::string& command, command::constraint::Follow follow) const;

    /**
     * What a command is to make, from its items and its target or from the selection, or what is
     * missing.
     **/
    [[nodiscard]] std::expected<command::constraint::Wanted, v3d::type::Failure> wanted(script::Arguments* arguments) const;

    /**
     * Run a change on the constraint a command names, or refuse when it names none there is.
     * @param command what begins a refusal
     **/
    Ran changed(script::Arguments* arguments, const std::string& command, const Change& change) const;

    /**
     * Set one of a constraint's numbers, or what it joins.
     **/
    [[nodiscard]] document::Outcome set(const Subject& subject, script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome number(const scene::constraint::Constraint& constraint, script::Arguments* arguments) const;
    [[nodiscard]] document::Outcome join(const Subject& subject, script::Arguments* arguments) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::constraint
