/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "JointCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app::rig {

/**
 **/
JointCommands::JointCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void JointCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    table->script("create::joint", { { "parent", Type::Item }, { "translation", Type::Vector } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(create(arguments, false)); });
    table->script("create::joint_2d", { { "parent", Type::Item }, { "translation", Type::Vector } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(create(arguments, true)); });
    table->script("joint::rest", { { "items", Type::Items }, { "keep_motion", Type::Boolean } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(items(*parts_.document->scene(), arguments, "items", "rest").and_then([this, arguments](const scene::Items& items) {
            const bool motion = arguments->boolean("keep_motion", []() { return false; });
            return parts_.document->rest(items, motion ? command::Rest::Keep::Motion : command::Rest::Keep::Keys);
        }));
    });
    table->script("joint::inherit", { { "items", Type::Items }, { "inherit", Type::Text }, { "keep_place", Type::Boolean } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(inherit(arguments)); });
    table->script("joint::length", { { "items", Type::Items }, { "length", Type::Number } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(items(*parts_.document->scene(), arguments, "items", "length").and_then([this, arguments](const scene::Items& items) -> document::Outcome {
            if (!arguments->has("length")) {
                return v3d::type::fail("length: a length is given, from 0");
            }
            return parts_.document->boneLength(items, static_cast<float>(arguments->number("length", []() { return 0.0; })));
        }));
    });
    table->script("joint::rig_name", { { "item", Type::Item }, { "name", Type::Text } }, [this](script::Arguments* arguments) {
        const scene::Scene& scene = *parts_.document->scene();
        const std::string named = arguments->text("item", [&scene]() {
            const scene::Items selected = scene.selection();
            return selected.size() == 1 ? selected.front()->name() : std::string();
        });
        const boost::shared_ptr<scene::item::Item> item = scene.named(named);
        const std::string name = arguments->text("name", []() { return std::string(); });
        return parts_.reporter.report(item ? parts_.document->rigName(item, name)
            : document::Outcome(v3d::type::fail(named.empty() ? "rig name: one 2D joint is selected or given" : "rig name: there is no item called " + named)));
    });
}

/**
 **/
document::Outcome JointCommands::inherit(script::Arguments* arguments) const {
    const std::string named = arguments->text("inherit", []() { return std::string(scene::item::flat::name(scene::item::flat::Inherit::Normal)); });
    const std::optional<scene::item::flat::Inherit> inherit = scene::item::flat::inheritNamed(named);
    if (!inherit) {
        std::string choices;
        for (const scene::item::flat::Inherit each : scene::item::flat::INHERITS) {
            choices += (choices.empty() ? "" : ", ") + std::string(scene::item::flat::name(each));
        }
        return v3d::type::fail("inherit: " + named + " is not one of " + choices);
    }
    const bool keepPlace = arguments->boolean("keep_place", []() { return false; });
    return items(*parts_.document->scene(), arguments, "items", "inherit").and_then([&](const scene::Items& items) {
        return parts_.document->inherit(items, *inherit, keepPlace);
    });
}

/**
 **/
document::Outcome JointCommands::create(script::Arguments* arguments, bool flat) const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::string named = arguments->text("parent", [&scene]() {
        std::vector<std::string> selected;
        for (const boost::shared_ptr<scene::item::Item>& item : scene.selection()) {
            if (item->kind() == scene::item::Item::Kind::Joint || item->kind() == scene::item::Item::Kind::Joint2D) {
                selected.push_back(item->name());
            }
        }
        return selected.size() == 1 ? selected.front() : std::string();
    });
    const boost::shared_ptr<scene::item::Item> parent = named.empty() ? boost::shared_ptr<scene::item::Item>() : scene.named(named);
    if (!named.empty() && !parent) {
        return v3d::type::fail("joint: there is no item called " + named);
    }
    const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(parent);
    const boost::shared_ptr<scene::item::flat::Joint> above = scene::item::as<scene::item::flat::Joint>(parent);
    const glm::vec3 translation = arguments->vector("translation", [&joint, &above]() {
        if (above) {
            return above->tip();
        }
        return joint ? joint->tip() : glm::vec3(0.0F);
    });
    if (!flat && !above) {
        return parts_.document->createJoint(parent, translation);
    }
    if (translation.z != 0.0F) {
        return v3d::type::fail("joint: a 2D joint lies in its figure's plane, where z is 0");
    }
    return parts_.document->createJoint(parent, glm::vec2(translation));
}

};  // namespace v3d::editor::app::rig
