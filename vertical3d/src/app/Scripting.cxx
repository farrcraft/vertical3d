/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scripting.h"

#include <api/engine/Launch.h>
#include <api/log/Logger.h>
#include <api/script/Refused.h>
#include <api/script/Runtime.h>
#include <api/type/Failure.h>
#include <api/type/Place.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/script/Declarations.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Text.h>

#include <algorithm>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>

namespace v3d::editor::app {

/**
 **/
Scripting::Scripting(CommandTable* table) :
    table_(table) {
}

/**
 **/
void Scripting::bind() {
    CommandTable* table = table_;
    for (const auto& [name, parameters] : table->scripted()) {
        const std::string command = name;
        runtime_.bind(script::path(command), [table, command](const boost::json::array& arguments) {
            boost::json::object given;
            if (arguments.size() > 1 || (!arguments.empty() && !arguments.front().is_object() && !arguments.front().is_null())) {
                throw v3d::script::Refused(script::path(command) + " takes one object of arguments");
            }
            if (!arguments.empty() && arguments.front().is_object()) {
                given = arguments.front().as_object();
            }
            if (const std::optional<std::string> problem = table->run(command, given)) {
                throw v3d::script::Refused(*problem);
            }
            return boost::json::value();
        });
    }
    runtime_.bind("console.log", [table](const boost::json::array& arguments) {
        std::string said;
        for (const boost::json::value& each : arguments) {
            said += (said.empty() ? "" : " ") + (each.is_string() ? std::string(each.as_string()) : boost::json::serialize(each));
        }
        table->journal()->add(script::Journal::Kind::Said, said);
        return boost::json::value();
    });
}

/**
 **/
void Scripting::line(const std::string& source) {
    const boost::shared_ptr<script::Journal>& journal = table_->journal();
    journal->add(script::Journal::Kind::Typed, source);
    const std::expected<std::string, v3d::type::Failure> result = runtime_.run(source, "console");
    if (!result) {
        // the console is the only source, so the journal gives the line and column alone
        const std::optional<v3d::type::Place>& place = result.error().place;
        const std::string where = place && place->line > 0 ? std::to_string(place->line) + ":" + std::to_string(place->column) + " " : "";
        journal->add(script::Journal::Kind::Failed, where + result.error().reason);
    } else if (!result->empty()) {
        journal->add(script::Journal::Kind::Said, *result);
    }
}

/**
 **/
bool Scripting::startup(const v3d::engine::Launch& launch, const v3d::log::Logger& logger) {
    if (std::ranges::find(launch.rest, std::string_view(SCRIPT)) == launch.rest.end()) {
        return true;
    }
    const std::optional<std::string> file = launch.option(SCRIPT);
    if (!file) {
        logger.get()->error("{} needs the script file to run", SCRIPT);
        return false;
    }
    std::ifstream stream(*file, std::ios::binary);
    if (!stream) {
        logger.get()->error("The script {} cannot be read", *file);
        return false;
    }
    const std::string source{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    const std::expected<std::string, v3d::type::Failure> result = runtime_.run(source, *file);
    if (!result) {
        logger.get()->error("The script {} stopped: {}", *file, result.error().describe());
        return false;
    }
    logger.get()->info("Ran the script {}", *file);
    return true;
}

/**
 **/
std::string Scripting::declarations() const {
    return script::declarations(table_->scripted());
}

};  // namespace v3d::editor::app
