/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turns.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Joints.h"
#include "Made.h"
#include "Stay.h"
#include "Turning.h"

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::chain {

namespace {

using scene::evaluation::Evaluation;
using scene::item::Item;
using scene::item::Joint;

/**
 * A distance too short to have a direction.
 **/
constexpr float SHORT = 1e-6F;

/**
 * The way from a joint to the one of those beneath it that is nearest to the way its axis runs.
 * @return the way in the space of the turning, or nothing when none is beneath it, or all are at it
 **/
std::optional<glm::vec3> nearest(const scene::Scene& scene, const Evaluation& shown, const Item& joint, const Turning& turning) {
    std::optional<glm::vec3> found;
    float most = 0.0F;
    for (const boost::shared_ptr<Item>& child : below(scene, joint)) {
        const glm::vec3 way = turning.toward(origin(shown, *child));
        const float length = glm::length(way);
        if (!(length > SHORT)) {
            continue;
        }
        const float along = glm::dot(way / length, turning.axis);
        if (!found || along > most) {
            found = way;
            most = along;
        }
    }
    return found;
}

/**
 * The way a joint's bone runs in the world.
 **/
glm::vec3 running(const Evaluation& shown, const Item& joint) {
    const glm::vec3 axis = joint.kind() == Item::Kind::Joint ? scene::item::along(static_cast<const Joint&>(joint).axis()) : glm::vec3(1.0F, 0.0F, 0.0F);
    return glm::mat3(shown.placed(joint.id()).world) * axis;
}

/**
 * The way the bone of the nearest joint above one runs in the world.
 * @param ways the way the bone of each joint turned so far runs, by the joint's id
 **/
std::optional<glm::vec3> runningAbove(const scene::Scene& scene, const Evaluation& shown, const Item& joint, const std::unordered_map<unsigned int, glm::vec3>& ways) {
    for (const boost::shared_ptr<Item>& above : scene.ancestors(joint.id())) {
        if (above->kind() == joint.kind()) {
            const auto turned = ways.find(above->id());
            return turned == ways.end() ? running(shown, *above) : turned->second;
        }
    }
    return std::nullopt;
}

};  // namespace

/**
 **/
Made orient(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const std::optional<Joint::Axis>& axis) {
    const std::string what = "orient joint";
    const std::expected<scene::Items, v3d::type::Failure> joints = jointsOf(items, what);
    if (!joints) {
        return std::unexpected(joints.error());
    }
    const Evaluation shown = scene::evaluation::unsolved(*scene, scene->evaluate());
    std::vector<Stay::Move> moves;
    // the way the bone of each joint runs in the world
    std::unordered_map<unsigned int, glm::vec3> ways;
    for (const boost::shared_ptr<Item>& item : downward(*scene, *joints)) {
        const boost::shared_ptr<Joint> joint = scene::item::as<Joint>(item);
        if (!joint && axis && *axis != Joint::Axis::X) {
            return v3d::type::fail(what + ": " + item->name() + " is a 2D joint, whose bone runs along x");
        }
        const Joint::Axis runs = joint ? axis.value_or(joint->axis()) : Joint::Axis::X;
        const Turning turning(shown.placed(item->id()), scene::item::along(runs));
        if (!(glm::length(turning.axis) > 0.0F)) {
            return v3d::type::fail(what + ": " + item->name() + " is scaled to nothing");
        }
        Stay::Move move{ .item = item, .axis = runs };
        std::optional<glm::vec3> way = nearest(*scene, shown, *item, turning);
        if (way) {
            move.length = glm::length(*way) / glm::length(turning.axis);
        } else if (const std::optional<glm::vec3> followed = runningAbove(*scene, shown, *item, ways)) {
            way = glm::inverse(glm::mat3(turning.space)) * *followed;
        }
        if (!way) {
            continue;
        }
        move.world = turning.turned(*way);
        ways[item->id()] = glm::mat3(turning.space) * *way;
        moves.push_back(move);
    }
    const Stay::Made made = Stay::displace(scene, moves, what);
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Change{ .said = what + ": the axis of every joint given runs along its bone already" };
    }
    (*made)->redo();
    const std::string count = joints->size() == 1 ? joints->front()->name() : std::to_string(joints->size()) + " joints";
    return Change{ .command = *made, .said = "turned " + count + " along the bone" };
}

/**
 **/
std::optional<Stay::Move> reaching(const boost::shared_ptr<Item>& joint, const scene::evaluation::Placed& placed, const glm::vec3& place) {
    const boost::shared_ptr<Joint> solid = scene::item::as<Joint>(joint);
    const Turning turning(placed, scene::item::along(solid ? solid->axis() : Joint::Axis::X));
    const glm::vec3 way = turning.toward(place);
    const float unit = glm::length(turning.axis);
    if (!(glm::length(way) > SHORT) || !(unit > 0.0F)) {
        return std::nullopt;
    }
    return Stay::Move{ .item = joint, .world = turning.turned(way), .length = glm::length(way) / unit };
}

/**
 **/
Made displace(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const Offset& offset) {
    const std::string what = "move joint";
    const std::expected<scene::Items, v3d::type::Failure> joints = jointsOf(items, what);
    if (!joints) {
        return std::unexpected(joints.error());
    }
    const Evaluation shown = scene::evaluation::unsolved(*scene, scene->evaluate());
    const glm::mat3 turn = glm::mat3_cast(scene::fromEuler(offset.rotation, Item::Order::XYZ));
    std::vector<Stay::Move> moves;
    for (const boost::shared_ptr<Item>& item : offset.beneath ? scene->uppermost(*joints) : *joints) {
        const glm::mat4 world = shown.placed(item->id()).world;
        const glm::mat3 linear = turn * glm::mat3(world);
        moves.push_back({ .item = item, .world = glm::mat4(glm::vec4(linear[0], 0.0F), glm::vec4(linear[1], 0.0F), glm::vec4(linear[2], 0.0F),
            world[3] + glm::vec4(offset.translation, 0.0F)), .beneath = offset.beneath });
    }
    const Stay::Made made = Stay::displace(scene, moves, what);
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Change{ .said = what + ": the joints given are there already" };
    }
    (*made)->redo();
    const std::string count = joints->size() == 1 ? joints->front()->name() : std::to_string(joints->size()) + " joints";
    return Change{ .command = *made, .said = "moved " + count + ", with the meshes left as they are" + ((*made)->exact() ? "" : " but for a shear a part cannot hold") };
}

};  // namespace v3d::editor::command::chain
