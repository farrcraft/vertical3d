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
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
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
        [this](script::Arguments* arguments) { return parts_.reporter.report(create(arguments)); });
    table->script("joint::rest", { { "items", Type::Items }, { "keep_motion", Type::Boolean } }, [this](script::Arguments* arguments) {
        return parts_.reporter.report(items(*parts_.document->scene(), arguments, "items", "rest").and_then([this, arguments](const scene::Items& items) {
            const bool motion = arguments->boolean("keep_motion", []() { return false; });
            return parts_.document->rest(items, motion ? command::Rest::Keep::Motion : command::Rest::Keep::Keys);
        }));
    });
}

/**
 **/
document::Outcome JointCommands::create(script::Arguments* arguments) const {
    const scene::Scene& scene = *parts_.document->scene();
    const std::string named = arguments->text("parent", [&scene]() {
        const std::vector<boost::shared_ptr<scene::item::Joint>> selected = scene.selected<scene::item::Joint>();
        return selected.size() == 1 ? selected.front()->name() : std::string();
    });
    const boost::shared_ptr<scene::item::Item> parent = named.empty() ? boost::shared_ptr<scene::item::Item>() : scene.named(named);
    if (!named.empty() && !parent) {
        return v3d::type::fail("joint: there is no item called " + named);
    }
    const glm::vec3 translation = arguments->vector("translation", [&parent]() {
        const boost::shared_ptr<scene::item::Joint> above = scene::item::as<scene::item::Joint>(parent);
        return above ? above->tip() : glm::vec3(0.0F);
    });
    return parts_.document->createJoint(parent, translation);
}

};  // namespace v3d::editor::app::rig
