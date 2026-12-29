/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Returns.h"

#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/command/Transform.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <expected>
#include <iterator>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <vector>

#include "Joints.h"
#include "Made.h"
#include "Posing.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::command::chain {

namespace {

using scene::evaluation::Placed;
using scene::item::Item;

/**
 * Pose joints, with a key while auto key is on.
 * @param kind which pose they go to
 **/
Change pose(const boost::shared_ptr<scene::Scene>& scene, const std::vector<Posing>& poses, const std::string& kind) {
    const std::string what = "to " + kind + " pose";
    std::vector<Transform::Change> changes;
    std::vector<Keyed::Change> keyed;
    for (const Posing& each : poses) {
        if (each.still()) {
            continue;
        }
        const scene::Pose held = scene::pose(*each.item);
        Transform::Change change{ .item = each.item, .before = held.placement, .after = each.wanted.placement };
        scene::Pose before = held;
        scene::Pose after = held;
        before.placement = each.shown.placement;
        after.placement = each.wanted.placement;
        if (held.flat && each.shown.flat && each.wanted.flat) {
            change.after = held.placement;
            change.flat = Transform::Flat{ .before = held.flat->own, .after = each.wanted.flat->own };
            scene::item::flat::Pose own = *held.flat;
            own.own = each.shown.flat->own;
            before = held;
            before.flat = own;
            own.own = each.wanted.flat->own;
            after = held;
            after.flat = own;
        }
        changes.push_back(change);
        keyed.push_back({ .item = each.item, .before = before, .after = after });
    }
    if (changes.empty()) {
        return { .said = what + ": every joint given stands so already" };
    }
    const boost::shared_ptr<Transform> command = boost::make_shared<Transform>(changes, what);
    command->redo();
    const std::string count = changes.size() == 1 ? changes.front().item->name() : std::to_string(changes.size()) + " joints";
    return { .command = Keyed::record(scene, command, keyed), .said = "put " + count + " back at the " + kind + " pose" };
}

/**
 * Whether two placements in the space of a joint's parent are one, as two skins bound together
 * have it.
 **/
bool agree(const v3d::type::Transform& first, const v3d::type::Transform& second) {
    constexpr float NEAR = 1e-4F;
    const float size = 1.0F + glm::length(first.position);
    return glm::distance(first.position, second.position) <= NEAR * size && std::abs(glm::dot(first.rotation, second.rotation)) >= 1.0F - NEAR &&
        glm::distance(first.scale, second.scale) <= NEAR * (1.0F + glm::length(first.scale));
}

/**
 * Where a skin had a joint when it was bound, in the world as its mesh stands now.
 **/
std::optional<glm::mat4> boundAt(const scene::deform::Skinning& skinning, const Item& joint, const glm::mat4& mesh) {
    const auto found = std::ranges::find(skinning.binds, joint.documentId(), &scene::deform::Skinning::Bind::joint);
    if (found == skinning.binds.end()) {
        return std::nullopt;
    }
    return mesh * glm::inverse(found->matrix);
}

/**
 * Where a joint is to stand in its parent's space, by each skin that follows it.
 * @param parent the item it is beneath, or an empty pointer
 * @param above where that stands, or null
 **/
std::vector<v3d::type::Transform> standings(const scene::Items& meshes, const scene::evaluation::Evaluation& shown, const Item& joint,
    const boost::shared_ptr<Item>& parent, const Placed* above) {
    std::vector<v3d::type::Transform> found;
    for (const boost::shared_ptr<Item>& item : meshes) {
        const glm::mat4 world = shown.placed(item->id()).world;
        for (const scene::deform::Deformer& each : static_cast<const scene::item::Mesh&>(*item).deformers().deformers()) {
            const std::optional<glm::mat4> bound = boundAt(each.skinning, joint, world);
            if (!bound) {
                continue;
            }
            const std::optional<glm::mat4> beside = parent ? boundAt(each.skinning, *parent, world) : std::nullopt;
            const glm::mat4 from = beside.value_or(above == nullptr ? glm::mat4(1.0F) : above->world);
            found.push_back(scene::evaluation::placement(glm::inverse(from) * *bound));
        }
    }
    return found;
}

/**
 * Where what a joint is beneath stands, with some of the joints above it posed.
 * @param placed where each joint posed so far then stands, by the joint's id
 **/
std::optional<Placed> placedAbove(const scene::Scene& scene, const scene::evaluation::Evaluation& shown, const Item& joint,
    const std::unordered_map<unsigned int, Placed>& placed) {
    std::optional<Placed> above;
    const scene::Items ancestors = scene.ancestors(joint.id());
    for (const boost::shared_ptr<Item>& each : std::views::reverse(ancestors)) {
        const auto found = placed.find(each->id());
        above = found != placed.end() ? found->second : scene::evaluation::under(shown.pose(*each), above ? &*above : nullptr);
    }
    return above;
}

/**
 * The pose that has a joint stand at a place in its parent's space.
 **/
Posing standing(const boost::shared_ptr<scene::item::Joint>& joint, const scene::Pose& shown, const v3d::type::Transform& place) {
    Posing posing{ .item = joint, .shown = shown, .wanted = shown };
    posing.wanted.placement = scene::item::fromRest(joint->rest(), place);
    if (glm::dot(posing.wanted.placement.rotation, shown.placement.rotation) < 0.0F) {
        // two quaternions of opposite sign are one rotation, and the nearer is taken
        posing.wanted.placement.rotation = -posing.wanted.placement.rotation;
    }
    return posing;
}

};  // namespace

/**
 **/
Made toRest(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, bool whole) {
    const std::string what = "to rest pose";
    const std::expected<scene::Items, v3d::type::Failure> joints = jointsOf(items, what);
    if (!joints) {
        return std::unexpected(joints.error());
    }
    const scene::evaluation::Evaluation shown = scene->evaluate();
    std::vector<Posing> poses;
    for (const boost::shared_ptr<Item>& item : whole ? skeletons(*scene, *joints) : *joints) {
        const scene::Pose stood = shown.pose(*item);
        Posing posing{ .item = item, .shown = stood, .wanted = stood };
        posing.wanted.placement = {};
        if (posing.wanted.flat) {
            posing.wanted.flat->own = {};
        }
        poses.push_back(posing);
    }
    return pose(scene, poses, "rest");
}

/**
 **/
Made toBind(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const boost::shared_ptr<scene::item::Mesh>& mesh, bool whole) {
    const std::string what = "to bind pose";
    const std::expected<scene::Items, v3d::type::Failure> joints = jointsOf(items, what);
    if (!joints) {
        return std::unexpected(joints.error());
    }
    scene::Items meshes;
    std::ranges::copy_if(scene->items(), std::back_inserter(meshes),
        [&mesh](const boost::shared_ptr<Item>& item) { return item->kind() == Item::Kind::Mesh && (!mesh || item == mesh); });

    const scene::evaluation::Evaluation shown = scene->evaluate();
    std::vector<Posing> poses;
    // where each joint posed so far then stands
    std::unordered_map<unsigned int, Placed> placed;
    for (const boost::shared_ptr<Item>& item : downward(*scene, whole ? skeletons(*scene, *joints) : *joints)) {
        const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(item);
        if (!joint) {
            return v3d::type::fail(what + ": " + item->name() + " is a 2D joint, whose bind pose is its rest");
        }
        const std::optional<Placed> above = placedAbove(*scene, shown, *item, placed);
        const std::vector<v3d::type::Transform> stands = standings(meshes, shown, *item, scene->parent(item->id()), above ? &*above : nullptr);
        if (stands.empty()) {
            if (whole) {
                continue;
            }
            return v3d::type::fail(what + ": no skin " + (mesh ? "of " + mesh->name() + " " : std::string()) + "follows " + item->name());
        }
        const bool differ = std::ranges::any_of(stands, [&stands](const v3d::type::Transform& each) { return !agree(stands.front(), each); });
        if (differ) {
            return v3d::type::fail(what + ": " + item->name() + " stood in several places when skins were bound to it, so name one mesh");
        }
        const Posing posing = standing(joint, shown.pose(*item), stands.front());
        placed[item->id()] = scene::evaluation::under(posing.wanted, above ? &*above : nullptr);
        poses.push_back(posing);
    }
    if (poses.empty()) {
        return v3d::type::fail(what + ": no skin follows a joint of the skeleton");
    }
    return pose(scene, poses, "bind");
}

};  // namespace v3d::editor::command::chain
