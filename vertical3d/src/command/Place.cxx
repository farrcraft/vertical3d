/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Place.h"

#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <unordered_map>
#include <vector>

#include "Command.h"
#include "Keyed.h"
#include "Placement.h"
#include "Transform.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command {

namespace {

/**
 * How far the lengths of a matrix's axes may differ, and how far from square they may be, as a
 * fraction of the longest, for its scale to be even.
 **/
constexpr float EVEN = 1e-4F;

/**
 * The amount a matrix scales by, when its scale is even: the same positive amount on every axis,
 * with no shear and no mirror.
 * @return the amount, or nothing when the scale is not even
 **/
std::optional<float> even(const glm::mat4& matrix) {
    const glm::mat3 axes(matrix);
    const glm::vec3 lengths(glm::length(axes[0]), glm::length(axes[1]), glm::length(axes[2]));
    const float longest = std::max({ lengths.x, lengths.y, lengths.z });
    if (!std::isfinite(longest) || longest <= 0.0F || glm::determinant(axes) <= 0.0F) {
        return std::nullopt;
    }
    for (glm::length_t first = 0; first < 3; first++) {
        const glm::length_t second = (first + 1) % 3;
        if (std::abs(lengths[first] - lengths[second]) > EVEN * longest ||
            std::abs(glm::dot(axes[first], axes[second])) > EVEN * longest * longest) {
            return std::nullopt;
        }
    }
    return lengths.x;
}

/**
 * The world matrix of an item's parent, once each item placed before it stands where it was put.
 * @param placed the world matrix of each item placed so far, by id
 **/
glm::mat4 parentWorld(const scene::Scene& scene, const scene::evaluation::Evaluation& shown, const scene::item::Item& item,
    const std::unordered_map<unsigned int, glm::mat4>& placed) {
    glm::mat4 below(1.0F);
    for (const boost::shared_ptr<scene::item::Item>& above : scene.ancestors(item.id())) {
        const auto found = placed.find(above->id());
        if (found != placed.end()) {
            return found->second * below;
        }
        below = shown.placed(above->id()).local * below;
    }
    return below;
}

/**
 * Where an item stands, with the values given set as they are and the rotation turned in an order.
 **/
v3d::type::Transform taken(v3d::type::Transform placement, const Placing& placing, scene::item::Item::Order order) {
    if (placing.translation) {
        placement.position = *placing.translation;
    }
    if (placing.rotation) {
        placement.rotation = scene::fromEuler(*placing.rotation, order);
    }
    if (placing.scale) {
        placement.scale = *placing.scale;
    }
    return placement;
}

/**
 * An item's own placement once it stands somewhere else in its parent's space. A bone's is measured
 * from its rest. Each part no value was given for keeps the item's own numbers.
 * @param pose the item's pose as the scene shows it
 **/
v3d::type::Transform ownOf(const scene::Pose& pose, const Placing& placing, const v3d::type::Transform& stands) {
    if (!pose.rest) {
        return stands;
    }
    const v3d::type::Transform measured = scene::item::fromRest(*pose.rest, stands);
    v3d::type::Transform own = pose.placement;
    if (placing.translation) {
        own.position = measured.position;
    }
    if (placing.rotation) {
        own.rotation = measured.rotation;
    }
    if (placing.scale) {
        own.scale = measured.scale;
    }
    return own;
}

/**
 * The placement in the parent's space that puts an item where values in the scene's space say.
 * @param own where the item stands in the parent's space, with the values given set as they are
 * @return the placement, or why the parent's world matrix cannot hold the values
 **/
std::expected<v3d::type::Transform, v3d::type::Failure> inScene(const scene::item::Item& item, const glm::mat4& parent, const Placing& placing,
    v3d::type::Transform own) {
    const float volume = glm::determinant(glm::mat3(parent));
    if (!std::isfinite(volume) || volume == 0.0F) {
        return v3d::type::fail("place: " + item.name() + "'s parents scale it by nothing on an axis, so it cannot be placed in the scene's space");
    }
    if (placing.rotation || placing.scale) {
        const std::optional<float> amount = even(parent);
        if (!amount) {
            return v3d::type::fail("place: " + item.name() + "'s parents do not scale it evenly, so it cannot take a rotation or a scale in the scene's space");
        }
        if (placing.rotation) {
            own.rotation = glm::normalize(glm::conjugate(glm::quat_cast(glm::mat3(parent) / *amount)) * own.rotation);
        }
        if (placing.scale) {
            own.scale = *placing.scale / *amount;
        }
    }
    if (placing.translation) {
        own.position = glm::vec3(glm::inverse(parent) * glm::vec4(*placing.translation, 1.0F));
    }
    return own;
}

};  // namespace

/**
 **/
std::expected<boost::shared_ptr<Command>, v3d::type::Failure> place(const boost::shared_ptr<scene::Scene>& scene,
    const scene::Items& items, const Placing& placing) {
    scene::Items ordered;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        if (item && std::ranges::find(ordered, item) == ordered.end()) {
            ordered.push_back(item);
        }
    }
    // an item placed in the scene's space is placed under where the items above it were put
    std::ranges::stable_sort(ordered, {}, [&scene](const boost::shared_ptr<scene::item::Item>& item) { return scene->ancestors(item->id()).size(); });

    const scene::evaluation::Evaluation shown = scene->evaluate();
    std::unordered_map<unsigned int, glm::mat4> placed;
    std::vector<Transform::Change> changes;
    std::vector<v3d::type::Transform> was;
    bool moved = false;
    for (const boost::shared_ptr<scene::item::Item>& item : ordered) {
        const scene::Pose pose = shown.pose(*item);
        const v3d::type::Transform from = pose.placement;
        v3d::type::Transform to = taken(pose.stands(), placing, item->order());
        if (placing.space == Placing::Space::Scene) {
            const glm::mat4 parent = parentWorld(*scene, shown, *item, placed);
            const std::expected<v3d::type::Transform, v3d::type::Failure> local = inScene(*item, parent, placing, to);
            if (!local) {
                return std::unexpected(local.error());
            }
            to = *local;
            placed[item->id()] = parent * to.matrix();
        }
        to = ownOf(pose, placing, to);
        moved = moved || !same(from, to);
        changes.push_back({ .item = item, .before = item->placement(), .after = to });
        was.push_back(from);
    }
    if (!moved) {
        return boost::shared_ptr<Command>();
    }

    std::vector<Keyed::Change> keyed;
    for (std::size_t index = 0; index < changes.size(); index++) {
        const Transform::Change& change = changes[index];
        scene::Pose before = scene::pose(*change.item);
        before.placement = was[index];
        change.item->placement(change.after);
        keyed.push_back({ .item = change.item, .before = before, .after = scene::pose(*change.item) });
    }
    return Keyed::record(scene, boost::make_shared<Transform>(changes, "place"), keyed);
}

};  // namespace v3d::editor::command
