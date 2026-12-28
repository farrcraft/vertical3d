/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Outcome.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/figure/bone/Length.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <expected>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::document {

Outcome Document::createJoint(const boost::shared_ptr<scene::item::Item>& parent, const glm::vec3& translation) {
    const boost::shared_ptr<scene::item::Joint> joint = boost::make_shared<scene::item::Joint>();
    joint->rest({ .position = translation });
    joint->name("Joint");
    return commit(boost::make_shared<command::Create>(scene_, joint, "joint", parent), [&joint, &parent]() {
        return "created the joint " + joint->name() + (parent ? " beneath " + parent->name() : "");
    });
}

Outcome Document::createJoint(const boost::shared_ptr<scene::item::Item>& parent, const glm::vec2& translation) {
    const boost::shared_ptr<scene::item::flat::Joint> joint = boost::make_shared<scene::item::flat::Joint>();
    joint->pose({ .rest = { .translation = translation } });
    joint->name("Joint");
    return commit(boost::make_shared<command::Create>(scene_, joint, "2D joint", parent), [&joint, &parent]() {
        return "created the 2D joint " + joint->name() + (parent ? " beneath " + parent->name() : "");
    });
}

Outcome Document::inherit(const scene::Items& items, scene::item::flat::Inherit inherit, bool keepPlace) {
    if (items.empty()) {
        return v3d::type::fail("inherit: 2D joints are told what to inherit, and none was given");
    }
    const scene::evaluation::Evaluation shown = scene_->evaluate();
    std::vector<command::Edit::Change> changes;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(item);
        if (!joint) {
            return v3d::type::fail("inherit: " + (item ? item->name() + " is not a 2D joint" : "there is no item"));
        }
        const bool listed = std::ranges::any_of(changes, [&item](const command::Edit::Change& change) { return change.item == item; });
        if (listed || joint->pose().inherit == inherit) {
            continue;
        }
        command::Edit::Change change{ .item = item, .before = command::Edit::of(*item), .after = command::Edit::of(*item) };
        scene::item::flat::Pose given = joint->pose();
        given.inherit = inherit;
        const boost::shared_ptr<scene::item::Item> parent = scene_->parent(item->id());
        // a joint beneath no 2D joint inherits the whole of its space, so it stays where it is
        if (keepPlace && parent && parent->kind() == scene::item::Item::Kind::Joint2D) {
            const scene::item::flat::Pose pose = shown.pose(*item).flat.value_or(joint->pose());
            const scene::evaluation::Placed beneath = shown.placed(parent->id());
            const glm::mat3 above = scene::evaluation::planeOf(&beneath).joint;
            const std::optional<scene::item::flat::Placement> stands = scene::item::flat::localise(
                scene::item::flat::compose(pose.stands(), pose.inherit, &above), &above, inherit, pose.stands());
            if (stands) {
                given.rest = scene::item::flat::restFor(pose.rest, pose.own, *stands);
            }
            if (!stands || !scene::item::flat::valid(given.rest)) {
                return v3d::type::fail("inherit: " + item->name() + "'s parent is scaled by nothing on an axis, so the joint cannot stay where it is");
            }
        }
        change.after.pose.flat = given;
        changes.push_back(change);
    }
    const std::string named(scene::item::flat::name(inherit));
    if (changes.empty()) {
        return Done{ .message = "inherit: every joint given has " + named + " already", .undoable = false };
    }
    return commit(boost::make_shared<command::Edit>(changes, "inherit"),
        "gave " + Document::items(changes.size()) + " the inheritance " + named + (keepPlace ? ", keeping the place" : ""));
}

Outcome Document::rigName(const boost::shared_ptr<scene::item::Item>& item, const std::string& name) {
    const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(item);
    if (!joint) {
        return v3d::type::fail("rig name: " + (item ? item->name() + " is not a 2D joint, and only a 2D joint has a name in a rig" : "there is no item"));
    }
    std::unordered_set<std::string> taken;
    for (const boost::shared_ptr<scene::item::flat::Joint>& other : scene::figureOf(*scene_, joint)) {
        if (other != joint) {
            taken.insert(other->rigName());
        }
    }
    command::Edit::Change change{ .item = item, .before = command::Edit::of(*item), .after = command::Edit::of(*item) };
    // with no name given the rig names the joint as the item is named, unless another has that name
    const bool own = name.empty() && !taken.contains(joint->name());
    change.after.givenName = own ? std::string() : scene::Scene::unused(name.empty() ? joint->name() : name, taken);
    if (change.after.givenName == change.before.givenName) {
        return Done{ .message = "rig name: " + joint->name() + " is " + joint->rigName() + " in its rig already", .undoable = false };
    }
    return commit(boost::make_shared<command::Edit>(std::vector<command::Edit::Change>{ change }, "rig name"),
        [&joint]() { return "named " + joint->name() + " " + joint->rigName() + " in its rig"; });
}

Outcome Document::boneLength(const scene::Items& items, float length) {
    if (items.empty()) {
        return v3d::type::fail("length: joints are given a length, and none was given");
    }
    if (!scene::item::Bone::valid(length)) {
        return v3d::type::fail("length: a joint has a length of 0 or more");
    }
    command::figure::bone::Length::Bones bones;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        const boost::shared_ptr<scene::item::Bone> bone = command::figure::bone::Length::boneOf(item);
        if (!bone) {
            return v3d::type::fail("length: " + (item ? item->name() + " is not a joint" : "there is no item"));
        }
        if (std::ranges::find(bones, bone) == bones.end()) {
            bones.push_back(bone);
        }
    }
    const boost::shared_ptr<command::figure::bone::Length> command = boost::make_shared<command::figure::bone::Length>(bones, length);
    if (command->empty()) {
        return Done{ .message = "length: every joint given has that length already", .undoable = false };
    }
    return commit(command, "set the length of " + Document::items(bones.size()));
}

std::string Document::bearing(const scene::item::Item& joint, const scene::CutOff& cut) {
    std::vector<std::string> names = cut.slots;
    for (const std::string& skin : cut.skins) {
        names.push_back("the skin " + skin);
    }
    return joint.name() + " cannot leave its figure, since " + joined(names) + (names.size() == 1 ? " uses" : " use") + " it or a joint beneath it";
}

Outcome Document::rest(const scene::Items& items, command::Rest::Keep keep) {
    if (items.empty()) {
        return v3d::type::fail("rest: joints are given a rest, and none was given");
    }
    const command::Rest::Made made = command::Rest::take(scene_, items, keep);
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Done{ .message = "rest: every joint given stands at its rest already", .undoable = false };
    }
    const std::string kept = keep == command::Rest::Keep::Motion ? ", keeping the motion" : ", keeping the keys";
    return commit(*made, "made the pose of " + Document::items((*made)->size()) + " the rest" + kept);
}

};  // namespace v3d::editor::document
