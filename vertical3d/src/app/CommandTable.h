/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Journal.h>

#include <expected>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * What a command a script can run did: nothing to tell, or why it refused.
 **/
using Ran = std::expected<void, v3d::type::Failure>;

/**
 * Where each part of the editor registers its commands. A command registered through press(),
 * hold() or script() reads the editor's state back into the ui after it runs, so a check item
 * shows what the editor holds rather than remembering its own state. A name registered a second
 * time is refused, and kept so that it can be reported once the log exists.
 *
 * A command that sets a state the editor holds, such as a tool's mode or a view's shading, is
 * registered with a check that reads it. A menu item or toolbar button sending the command is
 * checked while the check is true, and every check is read again after a command runs.
 *
 * A command registered through script() can also be run by a script. However it is run, the
 * journal lists it as the line that runs it again, with every argument it ran with. It returns
 * why it refused, which is a script's refusal too.
 **/
class CommandTable final {
 public:
    /**
     * @param commands the engine's commands, which the table adds to
     * @param after run after each command registered through press() or hold()
     **/
    CommandTable(v3d::event::Commands* commands, std::function<void()> after);

    /**
     * Register a handler that runs on a press only. A release and a held key's repeat do
     * nothing.
     **/
    void press(const std::string& name, const v3d::event::Commands::PressHandler& handler);

    /**
     * Register a handler that receives the whole event, so it can tell a press from a release.
     **/
    void hold(const std::string& name, const v3d::event::Commands::Handler& handler);

    /**
     * Register a handler that receives the whole event, and is not followed by the read back.
     * A command that changes the areas follows itself with what the areas need instead.
     **/
    void add(const std::string& name, const v3d::event::Commands::Handler& handler);

    /**
     * A command a script can run. It is given what a script passed, and fills every parameter
     * left out from the editor's state, through the Arguments it is given. A menu or a key runs
     * it on a press with nothing passed. It returns why it refused, once it has said so.
     **/
    using Scripted = std::function<Ran(script::Arguments* arguments)>;

    /**
     * Register a command a script can run, with the parameters it takes.
     **/
    void script(const std::string& name, const std::vector<script::Parameter>& parameters, const Scripted& handler);

    /**
     * Register a command a script can run that takes nothing.
     **/
    void script(const std::string& name, const std::function<Ran()>& handler);

    /**
     * Run a command as a script does.
     * @param given the arguments, by parameter name
     * @return nothing, or why it did not do what it was asked: no command a script can run has
     *         the name, an argument does not suit it, or the command refused
     **/
    [[nodiscard]] Ran run(const std::string& name, const boost::json::object& given);

    /**
     * @return each command a script can run, by name, with the parameters it takes
     **/
    std::map<std::string, std::vector<script::Parameter>> scripted() const;

    /**
     * Register what says whether a command's state is the one the editor holds.
     **/
    void check(const std::string& name, const std::function<bool()>& on);

    /**
     * What says, for each command of a group whose states one thing holds, whether it is checked.
     **/
    using Checks = std::function<std::vector<std::pair<std::string, bool>>()>;

    /**
     * Register the checks of a group of commands, such as those that set a view's state.
     **/
    void checks(const Checks& group);

    /**
     * @return each command registered with a check, and whether it is checked now
     **/
    std::vector<std::pair<std::string, bool>> checked() const;

    /**
     * @return what was run and what was said
     **/
    const boost::shared_ptr<script::Journal>& journal() const noexcept;

    /**
     * @return the names registered a second time, whose handlers never run
     **/
    const std::vector<std::string>& refused() const noexcept;

    /**
     * Log each of those names as an error.
     **/
    void logRefused(const v3d::log::Logger& logger) const;

 private:
    /**
     * A command a script can run: what it takes, and its handler.
     **/
    struct Script final {
        std::vector<script::Parameter> parameters;
        Scripted handler;
    };

    /**
     * Run a command a script can run with some arguments, and list it in the journal.
     * @return what the command returned
     **/
    Ran execute(const std::string& name, const Script& command, script::Arguments arguments);

    v3d::event::Commands* commands_;
    std::function<void()> after_;
    std::vector<std::string> refused_;
    std::map<std::string, Script> scripts_;
    boost::shared_ptr<script::Journal> journal_;
    std::vector<Checks> checks_;
};

};  // namespace v3d::editor::app
