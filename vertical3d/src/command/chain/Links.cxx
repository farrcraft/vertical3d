/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Links.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/figure/bone/Length.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <expected>
#include <string>

#include "Joints.h"
#include "Made.h"
#include "Stay.h"
#include "Steps.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::chain {

namespace {

using scene::item::Bone;
using scene::item::Item;

/**
 * How near the end of a bone a joint is to stand at it, as a share of the bone.
 **/
constexpr float AT_END = 1e-3F;

/**
 * A new joint of the kind of the one above it, some way along to one beneath that.
 * @param reach where the lower joint is, in the space of the upper one
 **/
boost::shared_ptr<Bone> between(const Item& upper, const glm::vec3& reach, float at) {
    boost::shared_ptr<Bone> made;
    if (upper.kind() == Item::Kind::Joint2D) {
        const boost::shared_ptr<scene::item::flat::Joint> joint = boost::make_shared<scene::item::flat::Joint>();
        joint->pose({ .rest = { .translation = glm::vec2(reach) * at } });
        made = joint;
    } else {
        const boost::shared_ptr<scene::item::Joint> joint = boost::make_shared<scene::item::Joint>();
        joint->rest({ .position = reach * at });
        joint->axis(static_cast<const scene::item::Joint&>(upper).axis());
        made = joint;
    }
    made->name("Joint");
    made->length(glm::length(reach) * (1.0F - at));
    return made;
}

/**
 * The nearest joint of a joint's kind above it, or an empty pointer.
 **/
boost::shared_ptr<Item> above(const scene::Scene& scene, const Item& joint) {
    const scene::Items ancestors = scene.ancestors(joint.id());
    const auto found = std::ranges::find_if(ancestors, [&joint](const boost::shared_ptr<Item>& each) { return each->kind() == joint.kind(); });
    return found == ancestors.end() ? nullptr : *found;
}

/**
 * Why an item did not go beneath another.
 **/
std::string kept(const Parent& parent, const Item& item, const Item& to) {
    return item.name() + " cannot go beneath " + to.name() + (parent.refused().empty() ? "" : ", since " + parent.refused());
}

/**
 * Take one joint out.
 * @param said what the change says after its count, which this adds to
 **/
std::expected<void, v3d::type::Failure> takeOut(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<Item>& joint, Steps* steps, std::string* said) {
    const std::string what = "remove joint";
    if (const boost::shared_ptr<Item> nearest = above(*scene, *joint)) {
        const Stay::Made handed = Stay::hand(scene, { .from = joint, .to = nearest }, what);
        if (!handed) {
            return std::unexpected(handed.error());
        }
        steps->make(*handed);
    }
    // a chain that a constraint bends does not hang together without the joint, so it goes first
    if (const boost::shared_ptr<constraint::Change> released = constraint::Change::release(scene, *joint); !released->empty()) {
        steps->make(released);
        *said += released->said();
    }
    const boost::shared_ptr<Item> parent = scene->parent(joint->id());
    for (const boost::shared_ptr<Item>& child : scene->children(joint->id())) {
        const boost::shared_ptr<Parent> moved = boost::make_shared<Parent>(scene, Parent::Move{ .item = child, .parent = parent });
        if (moved->empty()) {
            return v3d::type::fail(what + ": " + (parent ? kept(*moved, *child, *parent) : child->name() + " cannot leave its figure, since something there uses it"));
        }
        steps->make(moved);
    }
    const boost::shared_ptr<Remove> removed = boost::make_shared<Remove>(scene, scene::Items{ joint });
    steps->make(removed);
    *said += removed->lost();
    return {};
}

};  // namespace

/**
 **/
Made insert(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<Item>& lower, float at) {
    const std::string what = "insert joint";
    if (!isJoint(lower)) {
        return v3d::type::fail(what + ": " + (lower ? lower->name() + " is not a joint" : "there is no item"));
    }
    const boost::shared_ptr<Item> upper = scene->parent(lower->id());
    if (!upper || upper->kind() != lower->kind()) {
        return v3d::type::fail(what + ": " + lower->name() + " is not directly beneath a joint of its kind");
    }
    const bool inside = at > 0.0F && at < 1.0F;
    if (!inside) {
        return v3d::type::fail(what + ": the place is above 0 and below 1, along the line from one joint to the other");
    }
    const scene::Pose pose = scene->evaluate().pose(*lower);
    const glm::vec3 reach = pose.flat ? glm::vec3(pose.flat->stands().translation, 0.0F) : pose.stands().position;
    const float length = glm::length(reach);
    if (!(length > 0.0F)) {
        return v3d::type::fail(what + ": " + lower->name() + " stands where " + upper->name() + " does");
    }
    const boost::shared_ptr<Bone> bone = figure::bone::Length::boneOf(upper);
    const bool ends = glm::distance(bone->tip(), reach) <= AT_END * length;

    const boost::shared_ptr<Bone> made = between(*upper, reach, at);
    Steps steps;
    steps.make(boost::make_shared<Create>(scene, made, "joint", upper));
    const boost::shared_ptr<Parent> moved = boost::make_shared<Parent>(scene, Parent::Move{ .item = lower, .parent = made });
    if (moved->empty()) {
        return v3d::type::fail(what + ": " + kept(*moved, *lower, *made));
    }
    steps.make(moved);
    if (ends) {
        steps.make(boost::make_shared<figure::bone::Length>(figure::bone::Length::Bones{ bone }, bone->length() * at));
    }
    return Change{ .command = steps.keep(what), .said = "inserted " + made->name() + " between " + upper->name() + " and " + lower->name() };
}

/**
 **/
Made remove(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) {
    const std::string what = "remove joint";
    const std::expected<scene::Items, v3d::type::Failure> joints = jointsOf(items, what);
    if (!joints) {
        return std::unexpected(joints.error());
    }
    Steps steps;
    std::string lost;
    for (const boost::shared_ptr<Item>& joint : *joints) {
        if (const std::expected<void, v3d::type::Failure> taken = takeOut(scene, joint, &steps, &lost); !taken) {
            return std::unexpected(taken.error());
        }
    }
    const std::string count = joints->size() == 1 ? joints->front()->name() : std::to_string(joints->size()) + " joints";
    return Change{ .command = steps.keep(what), .said = "removed " + count + ", keeping what was beneath" + lost };
}

/**
 **/
Made connect(const boost::shared_ptr<scene::Scene>& scene, const Link& link) {
    const std::string what = "connect joint";
    for (const boost::shared_ptr<Item>& each : { link.joint, link.to }) {
        if (!isJoint(each)) {
            return v3d::type::fail(what + ": " + (each ? each->name() + " is not a joint" : "there is no item"));
        }
    }
    if (link.joint->kind() != link.to->kind()) {
        return v3d::type::fail(what + ": a 2D joint goes beneath a 2D joint, and a joint beneath a joint");
    }
    Steps steps;
    const bool there = scene->parent(link.joint->id()) == link.to;
    if (!there) {
        const boost::shared_ptr<Parent> moved = boost::make_shared<Parent>(scene, Parent::Move{ .item = link.joint, .parent = link.to });
        if (moved->empty()) {
            return v3d::type::fail(what + ": " + kept(*moved, *link.joint, *link.to));
        }
        steps.make(moved);
    }
    bool stands = true;
    if (link.tip) {
        const scene::evaluation::Evaluation shown = scene::evaluation::unsolved(*scene, scene->evaluate());
        glm::mat4 world = shown.placed(link.joint->id()).world;
        world[3] = shown.placed(link.to->id()).world * glm::vec4(figure::bone::Length::boneOf(link.to)->tip(), 1.0F);
        const Stay::Made put = Stay::displace(scene, { { .item = link.joint, .world = world, .beneath = true } }, what);
        if (!put) {
            return std::unexpected(put.error());
        }
        stands = (*put)->empty();
        if (!stands) {
            steps.make(*put);
        }
    }
    const std::string place = std::string(there ? " is" : "") + " beneath " + link.to->name() + (link.tip ? ", at the end of its bone" : "");
    if (there && stands) {
        return Change{ .said = what + ": " + link.joint->name() + place + " already" };
    }
    const std::string moved = "moved " + link.joint->name() + " to the end of " + link.to->name() + "'s bone";
    return Change{ .command = steps.keep(what), .said = there ? moved : "connected " + link.joint->name() + place };
}

};  // namespace v3d::editor::command::chain
