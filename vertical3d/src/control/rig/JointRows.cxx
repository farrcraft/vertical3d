/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "JointRows.h"

#include <api/type/Transform.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/figure/bone/Length.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Parts.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::control::rig {

namespace {

using figure::LiveChange;
using figure::properties::Widgets;
using scene::item::Joint;

/**
 * A step that gives a joint other values.
 *
 * @param what names the change, such as "edit rest"
 * @param said what the change did, in words
 **/
LiveChange::Step edited(const boost::shared_ptr<Joint>& joint, const command::Edit::Values& after, const std::string& what, const std::string& said) {
    const command::Edit::Change change{ .item = joint, .before = command::Edit::of(*joint), .after = after };
    return { .command = boost::make_shared<command::Edit>(std::vector<command::Edit::Change>{ change }, what), .item = joint, .said = said,
        .empty = command::Edit::same(change.before, after) };
}

/**
 * A joint given another rest, or nothing for a rest a joint cannot have.
 **/
std::optional<LiveChange::Step> rested(const boost::shared_ptr<Joint>& joint, const v3d::type::Transform& rest) {
    if (!Joint::valid(rest)) {
        return std::nullopt;
    }
    command::Edit::Values after = command::Edit::of(*joint);
    after.pose.rest = rest;
    return edited(joint, after, "edit rest", "edited the rest of " + joint->name());
}

/**
 * A joint given another length, or nothing for a length a joint cannot have.
 **/
std::optional<LiveChange::Step> reaching(const boost::shared_ptr<Joint>& joint, float length) {
    if (!scene::item::Bone::valid(length)) {
        return std::nullopt;
    }
    const boost::shared_ptr<command::figure::bone::Length> command =
        boost::make_shared<command::figure::bone::Length>(command::figure::bone::Length::Bones{ joint }, length);
    return LiveChange::Step{ .command = command, .item = joint, .said = "set the length of " + joint->name(), .empty = command->empty() };
}

};  // namespace

/**
 **/
JointRows::JointRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void JointRows::draw(v3d::ui::Immediate* ui, const boost::shared_ptr<Joint>& joint) {
    const Widgets widgets(ui, parts_.live, "joint " + std::to_string(joint->documentId()));
    const v3d::type::Transform shown = joint->rest();
    // the angles are read closest to the last shown, so a drag past a quarter turn does not jump to
    // the other angles that give the same rotation
    if (turned_ != joint) {
        turned_ = joint;
        angles_ = glm::vec3(0.0F);
    }
    angles_ = scene::eulerNear(shown.rotation, angles_, joint->order());
    // each value goes into the rest as it is once the step before it is taken back
    const auto rest = [&joint](const auto& write) {
        v3d::type::Transform placement = joint->rest();
        write(&placement);
        return rested(joint, placement);
    };
    widgets.triple("Rest Translation", shown.position, Widgets::distance(scene::symbol(parts_.document->scene()->length())),
        [&rest](const glm::vec3& value) { return rest([&value](v3d::type::Transform* placement) { placement->position = value; }); });
    widgets.triple("Rest Rotation", angles_, Widgets::angle(), [&rest, &joint](const glm::vec3& value) {
        return rest([&](v3d::type::Transform* placement) { placement->rotation = scene::fromEuler(value, joint->order()); });
    });
    widgets.triple("Rest Scale", shown.scale, Widgets::plain(),
        [&rest](const glm::vec3& value) { return rest([&value](v3d::type::Transform* placement) { placement->scale = value; }); });
    bone(ui, joint);
}

/**
 **/
void JointRows::bone(v3d::ui::Immediate* ui, const boost::shared_ptr<Joint>& joint) const {
    ui->text("Bone");
    const Widgets widgets(ui, parts_.live, "joint " + std::to_string(joint->documentId()));
    widgets.number("Length", joint->length(), Widgets::distance(scene::symbol(parts_.document->scene()->length())),
        [&joint](float value) { return reaching(joint, value); });
    std::vector<std::string> names;
    for (const Joint::Axis each : Joint::AXES) {
        std::string name(scene::item::name(each));
        std::ranges::transform(name, name.begin(), [](unsigned char letter) { return static_cast<char>(std::toupper(letter)); });
        names.push_back(name);
    }
    const std::size_t chosen = static_cast<std::size_t>(std::ranges::find(Joint::AXES, joint->axis()) - Joint::AXES.begin());
    if (const std::optional<std::size_t> picked = widgets.choice("Axis", chosen, names)) {
        parts_.settle();
        command::Edit::Values after = command::Edit::of(*joint);
        after.axis = Joint::AXES.at(*picked);
        // a choice is a whole change, which ends as it is made
        parts_.live->follow("joint axis", { .changed = true, .finished = true },
            [&]() { return edited(joint, after, "edit axis", "ran the bone of " + joint->name() + " along " + names[*picked]); });
    }
}

};  // namespace v3d::editor::control::rig
