/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigureSkinCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "FigureParts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::rig {

namespace {

using Subject = command::figure::Change::Subject;
using Joints = std::vector<boost::shared_ptr<scene::item::flat::Joint>>;
using Made = std::function<document::Outcome(const Subject& subject, script::Arguments* arguments)>;

};  // namespace

/**
 **/
FigureSkinCommands::FigureSkinCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void FigureSkinCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    const auto figure = [this, table](const std::string& name, std::vector<script::Parameter> taken, const std::string& what, const Made& made) {
        taken.insert(taken.begin(), { "figure", Type::Item });
        table->script(name, taken, [this, what, made](script::Arguments* arguments) {
            return parts_.reporter.report(figureNamed(*parts_.document, arguments, what).and_then([&](const Subject& subject) { return made(subject, arguments); }));
        });
    };
    figure("skin::add", { { "name", Type::Text } }, "add skin", [this](const Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::addSkin(subject, textOf(arguments, "name")));
    });
    figure("skin::remove", { { "skin", Type::Text } }, "remove skin", [this](const Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->figure(command::figure::removeSkin(subject));
    });
    figure("skin::duplicate", { { "skin", Type::Text }, { "name", Type::Text } }, "duplicate skin", [this](const Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::duplicateSkin(subject, textOf(arguments, "name")));
    });
    figure("skin::rename", { { "skin", Type::Text }, { "name", Type::Text } }, "rename skin", [this](const Subject& subject, script::Arguments* arguments) {
        return parts_.document->figure(command::figure::renameSkin(subject, textOf(arguments, "name")));
    });
    figure("skin::reorder", { { "skin", Type::Text }, { "place", Type::Integer } }, "reorder skin",
        [this](const Subject& subject, script::Arguments* arguments) -> document::Outcome {
            const int place = arguments->has("place") ? arguments->integer("place", []() { return 0; }) : -1;
            if (place < 0) {
                return v3d::type::fail("reorder skin: a place is given, from 1 for the first after the default skin");
            }
            return parts_.document->figure(command::figure::reorderSkin(subject, static_cast<std::size_t>(place)));
        });
    figure("skin::wear", { { "skin", Type::Text } }, "wear skin", [this](const Subject& subject, script::Arguments* /*arguments*/) {
        return parts_.document->figure(command::figure::wearSkin(subject));
    });
    registerMembers(table);
}

/**
 **/
void FigureSkinCommands::registerMembers(CommandTable* table) const {
    using script::Type;
    table->script("skin::put", { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text }, { "skin", Type::Text }, { "into", Type::Text } },
        [this](script::Arguments* arguments) {
            return parts_.reporter.report(regionNamed(*parts_.document, *parts_.slots, arguments, "put in skin").and_then([&](const Subject& subject) {
                return parts_.document->figure(command::figure::putInSkin(subject, textOf(arguments, "into")));
            }));
        });
    table->script("skin::take", { { "figure", Type::Item }, { "slot", Type::Text }, { "region", Type::Text }, { "skin", Type::Text } },
        [this](script::Arguments* arguments) {
            return parts_.reporter.report(regionNamed(*parts_.document, *parts_.slots, arguments, "take from skin").and_then([&](const Subject& subject) {
                return parts_.document->figure(command::figure::takeFromSkin(subject));
            }));
        });
    const auto joints = [this, table](const std::string& name, const std::string& what, const auto& change) {
        table->script(name, { { "figure", Type::Item }, { "skin", Type::Text }, { "joints", Type::Items } }, [this, what, change](script::Arguments* arguments) {
            return parts_.reporter.report(figureNamed(*parts_.document, arguments, what).and_then([&](const Subject& subject) {
                return items(*subject.scene, arguments, "joints", what).and_then([&](const scene::Items& given) -> document::Outcome {
                    Joints named;
                    for (const boost::shared_ptr<scene::item::Item>& item : given) {
                        const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(item);
                        if (!joint) {
                            return v3d::type::fail(what + ": " + item->name() + " is not a 2D joint");
                        }
                        named.push_back(joint);
                    }
                    return parts_.document->figure(change(subject, named));
                });
            }));
        });
    };
    joints("skin::own", "own joints", &command::figure::ownJoints);
    joints("skin::disown", "disown joints", &command::figure::disownJoints);
}

};  // namespace v3d::editor::app::rig
