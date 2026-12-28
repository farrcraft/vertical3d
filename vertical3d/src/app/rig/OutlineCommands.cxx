/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "OutlineCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/rig/FigureParts.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/outline/Drawing.h>
#include <vertical3d/src/command/figure/outline/Ending.h>
#include <vertical3d/src/command/figure/outline/Following.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::app::rig {

namespace {

using Subject = command::figure::Change::Subject;
using Made = std::function<document::Outcome(const Subject& subject, script::Arguments* arguments)>;

/**
 * A choice a command was given, or nothing when it was left out.
 **/
std::optional<bool> choiceOf(script::Arguments* arguments, const std::string& name) {
    return arguments->has(name) ? std::optional(arguments->boolean(name, []() { return false; })) : std::nullopt;
}

command::figure::outline::Drawing drawingOf(const script::Arguments& arguments) {
    return { .points = arguments.pairs("points"), .handles = arguments.pairs("handles") };
}

command::figure::outline::Ending endingOf(script::Arguments* arguments) {
    return { .slot = arguments->has("end") ? std::optional(textOf(arguments, "end")) : std::nullopt, .outside = choiceOf(arguments, "outside") };
}

command::figure::outline::Following followingOf(script::Arguments* arguments) {
    return { .closed = choiceOf(arguments, "closed"), .constantSpeed = choiceOf(arguments, "constant_speed") };
}

};  // namespace

/**
 **/
OutlineCommands::OutlineCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void OutlineCommands::registerCommands(CommandTable* table) const {
    registerSlots(table);
    registerRegions(table);
}

/**
 **/
void OutlineCommands::registerSlots(CommandTable* table) const {
    using script::Type;
    const auto add = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text } });
        taken.push_back({ "name", Type::Text });
        taken.push_back({ "skin", Type::Text });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(slotNamed(*parts_.document, *parts_.slots, arguments, what).and_then([&](const Subject& subject) { return made(subject, arguments); }));
        });
    };
    add("slot::add_clip", { { "points", Type::Pairs }, { "end", Type::Text }, { "outside", Type::Boolean } }, "add clip",
        [this](const Subject& subject, script::Arguments* arguments) {
            return parts_.document->figure(command::figure::addClip(subject, drawingOf(*arguments), endingOf(arguments), textOf(arguments, "name")));
        });
    add("slot::add_box", { { "points", Type::Pairs } }, "add bounding box", [this](const Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::addBox(subject, drawingOf(*arguments), textOf(arguments, "name")));
    });
    add("slot::add_point", { { "translation", Type::Pair }, { "rotation", Type::Number } }, "add point",
        [this](const Subject& subject, script::Arguments* arguments) {
            const glm::vec2 translation = pairOf(*arguments, "translation").value_or(glm::vec2(0.0F));
            const float rotation = arguments->has("rotation") ? static_cast<float>(arguments->number("rotation", []() { return 0.0; })) : 0.0F;
            return parts_.document->figure(command::figure::addPoint(subject, translation, rotation, textOf(arguments, "name")));
        });
    add("slot::add_path", { { "points", Type::Pairs }, { "handles", Type::Pairs }, { "closed", Type::Boolean }, { "constant_speed", Type::Boolean } }, "add path",
        [this](const Subject& subject, script::Arguments* arguments) {
            return parts_.document->figure(command::figure::addPath(subject, drawingOf(*arguments), followingOf(arguments), textOf(arguments, "name")));
        });
}

/**
 **/
void OutlineCommands::registerRegions(CommandTable* table) const {
    using script::Type;
    const auto region = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text } });
        taken.push_back({ "skin", Type::Text });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(regionNamed(*parts_.document, *parts_.slots, arguments, what).and_then([&](const Subject& subject) { return made(subject, arguments); }));
        });
    };
    region("region::draw", { { "points", Type::Pairs }, { "handles", Type::Pairs } }, "draw region",
        [this](const Subject& subject, const script::Arguments* arguments) {
            return parts_.document->figure(command::figure::drawRegion(subject, drawingOf(*arguments)));
        });
    region("region::clip", { { "end", Type::Text }, { "outside", Type::Boolean } }, "end clip",
        [this](const Subject& subject, script::Arguments* arguments) -> document::Outcome {
            const command::figure::outline::Ending ending = endingOf(arguments);
            if (!ending.slot && !ending.outside) {
                return v3d::type::fail("end clip: give the slot it ends at, or whether it shows what is outside it");
            }
            return parts_.document->figure(command::figure::endClip(subject, ending));
        });
    region("region::path", { { "closed", Type::Boolean }, { "constant_speed", Type::Boolean } }, "change path",
        [this](const Subject& subject, script::Arguments* arguments) -> document::Outcome {
            const command::figure::outline::Following following = followingOf(arguments);
            if (!following.closed && !following.constantSpeed) {
                return v3d::type::fail("change path: give whether it is closed, or whether its speed is constant");
            }
            return parts_.document->figure(command::figure::changePath(subject, following));
        });
}

};  // namespace v3d::editor::app::rig
