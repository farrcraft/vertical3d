/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CommandTable.h"

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/script/Text.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 **/
CommandTable::CommandTable(v3d::event::Commands* commands, std::function<void()> after) :
    commands_(commands),
    after_(std::move(after)),
    journal_(boost::make_shared<script::Journal>()) {
}

/**
 **/
void CommandTable::press(const std::string& name, const v3d::event::Commands::PressHandler& handler) {
    if (!commands_->addPress(name, [this, handler]() {
        handler();
        after_();
    })) {
        refused_.push_back(name);
    }
}

/**
 **/
void CommandTable::hold(const std::string& name, const v3d::event::Commands::Handler& handler) {
    if (!commands_->add(name, [this, handler](const v3d::event::Event& event) {
        handler(event);
        after_();
    })) {
        refused_.push_back(name);
    }
}

/**
 **/
void CommandTable::add(const std::string& name, const v3d::event::Commands::Handler& handler) {
    if (!commands_->add(name, handler)) {
        refused_.push_back(name);
    }
}

/**
 **/
void CommandTable::script(const std::string& name, const std::vector<script::Parameter>& parameters, const Scripted& handler) {
    // a key or a menu has no one to give a refusal to, and its notice has said it
    const auto run = [this, name]() { std::ignore = execute(name, scripts_.at(name), script::Arguments()); };
    if (scripts_.contains(name) || !commands_->addPress(name, run)) {
        refused_.push_back(name);
        return;
    }
    scripts_.emplace(name, Script{ .parameters = parameters, .handler = handler });
}

/**
 **/
void CommandTable::script(const std::string& name, const std::function<Ran()>& handler) {
    script(name, {}, [handler](script::Arguments*) { return handler(); });
}

/**
 **/
Ran CommandTable::run(const std::string& name, const boost::json::object& given) {
    const auto found = scripts_.find(name);
    if (found == scripts_.end()) {
        return v3d::type::fail("no command a script can run is called " + script::path(name));
    }
    if (const std::optional<std::string> problem = script::Arguments::check(given, found->second.parameters)) {
        return v3d::type::fail(script::path(name) + ": " + *problem);
    }
    return execute(name, found->second, script::Arguments(given));
}

/**
 **/
std::map<std::string, std::vector<script::Parameter>> CommandTable::scripted() const {
    std::map<std::string, std::vector<script::Parameter>> each;
    for (const auto& [name, command] : scripts_) {
        each.emplace(name, command.parameters);
    }
    return each;
}

/**
 **/
const boost::shared_ptr<script::Journal>& CommandTable::journal() const noexcept {
    return journal_;
}

/**
 **/
Ran CommandTable::execute(const std::string& name, const Script& command, script::Arguments arguments) {
    // the line goes in before the command runs, so what it says follows it, and is written
    // again with the arguments it filled once it has run
    const std::uint64_t entry = journal_->add(script::Journal::Kind::Command, script::line(name, command.parameters, arguments.values()));
    const Ran ran = command.handler(&arguments);
    journal_->rewrite(entry, script::line(name, command.parameters, arguments.values()));
    after_();
    return ran;
}

/**
 **/
const std::vector<std::string>& CommandTable::refused() const noexcept {
    return refused_;
}

/**
 **/
void CommandTable::logRefused(const v3d::log::Logger& logger) const {
    for (const std::string& name : refused_) {
        logger.get()->error("{} is registered twice", name);
    }
}

/**
 **/
void CommandTable::check(const std::string& name, const std::function<bool()>& on) {
    checks_.emplace_back([name, on]() { return std::vector<std::pair<std::string, bool>>{ { name, on() } }; });
}

/**
 **/
void CommandTable::checks(const Checks& group) {
    checks_.push_back(group);
}

/**
 **/
std::vector<std::pair<std::string, bool>> CommandTable::checked() const {
    std::vector<std::pair<std::string, bool>> made;
    for (const Checks& group : checks_) {
        for (std::pair<std::string, bool>& each : group()) {
            made.push_back(std::move(each));
        }
    }
    return made;
}

};  // namespace v3d::editor::app
