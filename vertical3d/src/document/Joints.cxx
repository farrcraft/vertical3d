/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Outcome.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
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
