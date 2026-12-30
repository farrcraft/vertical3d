/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChainCommands.h"

#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/chain/Joints.h>
#include <vertical3d/src/command/chain/Links.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/command/chain/Mirror.h>
#include <vertical3d/src/command/chain/Returns.h>
#include <vertical3d/src/command/chain/Turns.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>
#include <vertical3d/src/tool/JointDraw.h>
#include <vertical3d/src/tool/Transform.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::app::rig {

namespace {

using script::Type;

/**
 * The selected joints, by their names in the scene's order.
 **/
std::vector<std::string> selected(const scene::Scene& scene) {
    std::vector<std::string> names;
    for (const boost::shared_ptr<scene::item::Item>& item : command::chain::downward(scene, scene.selection())) {
        if (command::chain::isJoint(item)) {
            names.push_back(item->name());
        }
    }
    return names;
}

};  // namespace

/**
 **/
ChainCommands::ChainCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void ChainCommands::registerCommands(CommandTable* table) const {
    table->script("joint::draw", [this]() -> Ran {
        parts_.tools.drawJoints();
        return {};
    });
    table->check("joint::draw", [this]() { return parts_.tools.joints->on(); });
    table->press("joint::move_alone", [this]() { parts_.tools.transform->alone(!parts_.tools.transform->alone()); });
    table->check("joint::move_alone", [this]() { return parts_.tools.transform->alone(); });

    table->script("joint::insert", { { "item", Type::Item }, { "at", Type::Number } }, [this](script::Arguments* arguments) { return insert(arguments); });
    table->script("joint::remove", { { "items", Type::Items } }, [this](script::Arguments* arguments) {
        return change(arguments, "remove joint", [](const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) { return command::chain::remove(scene, items); });
    });
    table->script("joint::connect", { { "item", Type::Item }, { "to", Type::Item }, { "to_tip", Type::Boolean } },
        [this](script::Arguments* arguments) { return connect(arguments); });
    table->script("joint::orient", { { "items", Type::Items }, { "axis", Type::Text }, { "whole", Type::Boolean } },
        [this](script::Arguments* arguments) { return orient(arguments); });
    table->script("joint::mirror", { { "items", Type::Items }, { "across", Type::Text } }, [this](script::Arguments* arguments) { return mirror(arguments); });
    table->script("joint::move", { { "items", Type::Items }, { "translation", Type::Vector }, { "rotation", Type::Vector }, { "beneath", Type::Boolean } },
        [this](script::Arguments* arguments) { return displace(arguments); });
    table->script("joint::to_rest", { { "items", Type::Items }, { "whole", Type::Boolean } }, [this](script::Arguments* arguments) {
        const bool whole = arguments->boolean("whole", []() { return false; });
        return change(arguments, "to rest pose",
            [whole](const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) { return command::chain::toRest(scene, items, whole); });
    });
    table->script("joint::to_bind", { { "items", Type::Items }, { "mesh", Type::Item }, { "whole", Type::Boolean } },
        [this](script::Arguments* arguments) { return toBind(arguments); });
    table->script("select::skeleton", { { "items", Type::Items } }, [this](script::Arguments* arguments) { return selectSkeletons(arguments); });
}

/**
 **/
Ran ChainCommands::insert(script::Arguments* arguments) const {
    const std::string name = arguments->text("item", [this]() {
        const std::vector<std::string> names = selected(*parts_.document->scene());
        return names.empty() || names.size() > 2 ? std::string() : names.back();
    });
    if (name.empty()) {
        return parts_.reporter.refuse("insert joint: a joint is selected or given, and the new one goes between it and the one above it");
    }
    const boost::shared_ptr<scene::item::Item> item = named(name);
    if (!item) {
        return parts_.reporter.refuse("insert joint: there is no item called " + name);
    }
    const double at = arguments->number("at", []() { return static_cast<double>(command::chain::HALFWAY); });
    return report(command::chain::insert(parts_.document->scene(), item, static_cast<float>(at)));
}

/**
 **/
Ran ChainCommands::connect(script::Arguments* arguments) const {
    const std::vector<std::string> names = [this]() {
        std::vector<std::string> found;
        for (const boost::shared_ptr<scene::item::Item>& item : parts_.document->scene()->selection()) {
            found.push_back(item->name());
        }
        return found;
    }();
    const auto filled = [&names](std::size_t place) { return names.size() == 2 ? names[place] : std::string(); };
    const std::string name = arguments->text("item", [&filled]() { return filled(1); });
    const std::string to = arguments->text("to", [&filled]() { return filled(0); });
    if (name.empty() || to.empty()) {
        return parts_.reporter.refuse("connect joint: two joints are selected or given");
    }
    const command::chain::Link link{ .joint = named(name), .to = named(to), .tip = arguments->boolean("to_tip", []() { return false; }) };
    if (!link.joint || !link.to) {
        return parts_.reporter.refuse("connect joint: there is no item called " + (link.joint ? to : name));
    }
    return report(command::chain::connect(parts_.document->scene(), link));
}

/**
 **/
Ran ChainCommands::orient(script::Arguments* arguments) const {
    std::optional<scene::item::Joint::Axis> axis;
    if (arguments->has("axis")) {
        const std::string text = arguments->text("axis", {});
        axis = scene::item::axisNamed(text);
        if (!axis) {
            return parts_.reporter.refuse("orient joint: " + text + " is not an axis, which is x, y, z, -x, -y or -z");
        }
    }
    const bool whole = arguments->boolean("whole", []() { return false; });
    return change(arguments, "orient joint", [&axis, whole](const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) -> command::chain::Made {
        const auto joints = command::chain::jointsOf(items, "orient joint");
        if (!joints) {
            return std::unexpected(joints.error());
        }
        return command::chain::orient(scene, whole ? command::chain::skeletons(*scene, *joints) : *joints, axis);
    });
}

/**
 **/
Ran ChainCommands::mirror(script::Arguments* arguments) const {
    const std::string across = arguments->text("across", []() { return std::string("x"); });
    if (across != "x" && across != "y" && across != "z") {
        return parts_.reporter.refuse("mirror joint: " + across + " is not an axis, which is x, y or z");
    }
    const auto axis = static_cast<command::chain::Across>(across.front() - 'x');
    return change(arguments, "mirror joint",
        [axis](const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) { return command::chain::mirror(scene, items, axis); });
}

/**
 **/
Ran ChainCommands::displace(script::Arguments* arguments) const {
    if (!arguments->has("translation") && !arguments->has("rotation")) {
        return parts_.reporter.refuse("move joint: give a translation or a rotation");
    }
    command::chain::Offset offset;
    if (arguments->has("translation")) {
        offset.translation = arguments->vector("translation", {});
    }
    if (arguments->has("rotation")) {
        offset.rotation = arguments->vector("rotation", {});
    }
    offset.beneath = arguments->boolean("beneath", []() { return false; });
    return change(arguments, "move joint",
        [&offset](const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) { return command::chain::displace(scene, items, offset); });
}

/**
 **/
Ran ChainCommands::toBind(script::Arguments* arguments) const {
    const bool whole = arguments->boolean("whole", []() { return false; });
    boost::shared_ptr<scene::item::Mesh> mesh;
    if (arguments->has("mesh")) {
        const std::string name = arguments->text("mesh", {});
        mesh = scene::item::as<scene::item::Mesh>(named(name));
        if (!mesh) {
            return parts_.reporter.refuse("to bind pose: there is no mesh called " + name);
        }
    }
    return change(arguments, "to bind pose",
        [&mesh, whole](const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) { return command::chain::toBind(scene, items, mesh, whole); });
}

/**
 **/
Ran ChainCommands::selectSkeletons(script::Arguments* arguments) const {
    scene::Scene& scene = *parts_.document->scene();
    const auto given = items(scene, arguments, "items", "select skeleton");
    if (!given) {
        return parts_.reporter.refuse(given.error().reason);
    }
    scene::Items joints = *given;
    std::erase_if(joints, [](const boost::shared_ptr<scene::item::Item>& item) { return !command::chain::isJoint(item); });
    if (joints.empty()) {
        return parts_.reporter.refuse("select skeleton: a joint is selected or given");
    }
    const scene::Items whole = command::chain::skeletons(scene, joints);
    scene.deselect();
    for (const boost::shared_ptr<scene::item::Item>& joint : whole) {
        joint->selected(true);
    }
    return parts_.reporter.report(document::Done{ .message = "selected " + document::counted(whole.size(), "joint", "joints"), .undoable = false });
}

/**
 **/
Ran ChainCommands::change(script::Arguments* arguments, const std::string& what,
    const std::function<command::chain::Made(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items)>& make) const {
    const auto found = items(*parts_.document->scene(), arguments, "items", what);
    if (!found) {
        return parts_.reporter.refuse(found.error().reason);
    }
    return report(make(parts_.document->scene(), *found));
}

/**
 **/
Ran ChainCommands::report(const command::chain::Made& made) const {
    return parts_.reporter.report(parts_.document->link(made));
}

/**
 **/
boost::shared_ptr<scene::item::Item> ChainCommands::named(const std::string& name) const {
    return parts_.document->scene()->named(name);
}

};  // namespace v3d::editor::app::rig
