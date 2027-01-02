/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Place.h"

#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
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
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command {

namespace {

namespace flat = scene::item::flat;

/**
 * How far the lengths of a matrix's axes may differ, and how far from square they may be, as a
 * fraction of the longest, for its scale to be even.
 **/
constexpr float EVEN = 1e-4F;

/**
 * How far off a plane a value given for a 2D joint may be, in units or in the sine of an angle.
 **/
constexpr float OFF_PLANE = 1e-4F;

/**
 * Where each item placed so far is, by id.
 **/
using Places = std::unordered_map<unsigned int, scene::evaluation::Placed>;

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
 * Where an item's parent is, once each item placed before it stands where it was put. An item that
 * a constraint poses is where the constraint has it.
 * @param placed where each item placed so far is, by id
 * @return where it is, or nothing for an item with no parent
 **/
std::optional<scene::evaluation::Placed> aboveOf(const scene::Scene& scene, const scene::evaluation::Evaluation& shown, const scene::item::Item& item,
    const Places& placed) {
    std::optional<scene::evaluation::Placed> above;
    const scene::Items ancestors = scene.ancestors(item.id());
    for (const boost::shared_ptr<scene::item::Item>& each : std::views::reverse(ancestors)) {
        if (const auto found = placed.find(each->id()); found != placed.end()) {
            above = found->second;
            continue;
        }
        const scene::evaluation::Placed stood = shown.placed(each->id());
        above = stood.solved ? stood : scene::evaluation::under(shown.pose(*each), above ? &*above : nullptr);
    }
    return above;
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
 * An item's own placement once it stands somewhere else in its parent's space. A joint's is
 * measured from its rest. Each part no value was given for keeps the item's own numbers.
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

/**
 * Give a 2D joint's placement the values given.
 * @param into what takes a point from the space the values are in to that of the figure's plane
 * @param turn how the plane is turned in the space the values are in
 * @param amount how far the plane is scaled there
 * @return nothing, or why the joint cannot hold the values
 **/
std::expected<void, v3d::type::Failure> takeFlat(const scene::item::Item& item, const Placing& placing, const glm::mat4& into, const glm::quat& turn, float amount,
    flat::Placement* placement) {
    if (placing.translation) {
        const glm::vec3 point(into * glm::vec4(*placing.translation, 1.0F));
        if (std::abs(point.z) > OFF_PLANE) {
            return v3d::type::fail("place: " + item.name() + " is a 2D joint, and the translation is off its figure's plane");
        }
        placement->translation = glm::vec2(point);
    }
    if (placing.rotation && placing.space == Placing::Space::Parent) {
        if (placing.rotation->x != 0.0F || placing.rotation->y != 0.0F) {
            return v3d::type::fail("place: " + item.name() + " is a 2D joint, which turns about z alone");
        }
        placement->rotation = placing.rotation->z;
    } else if (placing.rotation) {
        const glm::quat turned = glm::conjugate(turn) * scene::fromEuler(*placing.rotation, item.order());
        if (std::hypot(turned.x, turned.y) > OFF_PLANE) {
            return v3d::type::fail("place: " + item.name() + " is a 2D joint, and the rotation turns it off its figure's plane");
        }
        constexpr float HALF = 2.0F;
        placement->rotation = glm::degrees(HALF * std::atan2(turned.z, turned.w));
    }
    if (placing.scale) {
        placement->scale = glm::vec2(*placing.scale) / amount;
    }
    return {};
}

/**
 * How a 2D joint stands beneath its parent once values in the scene's space are set on it. They
 * are set on the joint as it stands in its figure's space, which is then taken apart beneath its
 * parent.
 * @param above where the joint's parent is, or null for none
 **/
std::expected<flat::Placement, v3d::type::Failure> flatInScene(const scene::item::Item& item, const flat::Pose& pose, const Placing& placing,
    const scene::evaluation::Placed* above) {
    const flat::Placement stood = pose.stands();
    const scene::evaluation::Placed::Flat plane = scene::evaluation::planeOf(above);
    const float volume = glm::determinant(glm::mat3(plane.space));
    const std::optional<float> amount = even(plane.space);
    const std::string whose = "place: the space of " + item.name() + "'s figure is ";
    if (!std::isfinite(volume) || volume == 0.0F) {
        return v3d::type::fail(whose + "scaled by nothing on an axis, so it cannot be placed in the scene's space");
    }
    if (!amount && (placing.rotation || placing.scale)) {
        return v3d::type::fail(whose + "not scaled evenly, so it cannot take a rotation or a scale in the scene's space");
    }
    const glm::mat3* const parent = above != nullptr && above->flat ? &plane.joint : nullptr;
    const std::optional<flat::Placement> held = flat::localise(flat::compose(stood, pose.inherit, parent), nullptr, flat::Inherit::Normal, stood);
    flat::Placement whole = held.value_or(stood);
    const float even = amount.value_or(1.0F);
    const glm::quat turn = amount ? glm::quat_cast(glm::mat3(plane.space) / even) : glm::identity<glm::quat>();
    if (auto taken = takeFlat(item, placing, glm::inverse(plane.space), turn, even, &whole); !taken) {
        return std::unexpected(taken.error());
    }
    const std::optional<flat::Placement> local = flat::localise(flat::compose(whole, flat::Inherit::Normal, nullptr), parent, pose.inherit, stood);
    if (!local) {
        return v3d::type::fail("place: " + item.name() + "'s parent is scaled by nothing on an axis, so it cannot be placed in the scene's space");
    }
    return *local;
}

/**
 * The own numbers that put a 2D joint where the values given say. A part no value changes keeps the
 * joint's own number.
 * @param above where the joint's parent is, or null for none
 **/
std::expected<flat::Placement, v3d::type::Failure> placeFlat(const scene::item::Item& item, const flat::Pose& pose, const Placing& placing,
    const scene::evaluation::Placed* above) {
    const bool inParent = placing.space == Placing::Space::Parent;
    std::expected<flat::Placement, v3d::type::Failure> stands = pose.stands();
    if (!inParent) {
        stands = flatInScene(item, pose, placing, above);
    } else if (auto taken = takeFlat(item, placing, glm::mat4(1.0F), glm::identity<glm::quat>(), 1.0F, &*stands); !taken) {
        return std::unexpected(taken.error());
    }
    if (!stands) {
        return stands;
    }
    const flat::Placement measured = flat::fromRest(pose.rest, *stands);
    flat::Placement own = pose.own;
    if (placing.translation) {
        own.translation = measured.translation;
    }
    // in the scene's space a turn and a scale change each other's numbers
    const bool both = !inParent && (placing.rotation || placing.scale);
    if (placing.rotation || both) {
        own.rotation = measured.rotation;
        own.shear = measured.shear;
    }
    if (placing.scale || both) {
        own.scale = measured.scale;
    }
    return own;
}

/**
 * Place one item, and give its pose the placement it then has.
 * @param above where the item's parent is, or null for none
 * @return the change to its placement, which is none when it is there already
 **/
std::expected<Transform::Change, v3d::type::Failure> placeOne(const boost::shared_ptr<scene::item::Item>& item, const Placing& placing,
    const scene::evaluation::Placed* above, scene::Pose* pose) {
    Transform::Change change{ .item = item, .before = item->placement(), .after = item->placement() };
    if (pose->flat) {
        const std::expected<flat::Placement, v3d::type::Failure> own = placeFlat(*item, *pose->flat, placing, above);
        if (!own) {
            return std::unexpected(own.error());
        }
        change.flat = Transform::Flat{ .before = static_cast<const flat::Joint&>(*item).pose().own, .after = *own };
        pose->flat->own = *own;
        return change;
    }
    v3d::type::Transform to = taken(pose->stands(), placing, item->order());
    if (placing.space == Placing::Space::Scene) {
        const std::expected<v3d::type::Transform, v3d::type::Failure> local = inScene(*item, above != nullptr ? above->world : glm::mat4(1.0F), placing, to);
        if (!local) {
            return std::unexpected(local.error());
        }
        to = *local;
    }
    change.after = ownOf(*pose, placing, to);
    pose->placement = change.after;
    return change;
}

/**
 * Whether two poses hold the same placement.
 **/
bool still(const scene::Pose& before, const scene::Pose& after) {
    return before.flat && after.flat ? same(before.flat->own, after.flat->own) : same(before.placement, after.placement);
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
    Places placed;
    std::vector<Transform::Change> changes;
    std::vector<scene::Pose> was;
    bool moved = false;
    for (const boost::shared_ptr<scene::item::Item>& item : ordered) {
        scene::Pose pose = shown.pose(*item);
        was.push_back(pose);
        const std::optional<scene::evaluation::Placed> above = aboveOf(*scene, shown, *item, placed);
        const scene::evaluation::Placed* const parent = above ? &*above : nullptr;
        const std::expected<Transform::Change, v3d::type::Failure> change = placeOne(item, placing, parent, &pose);
        if (!change) {
            return std::unexpected(change.error());
        }
        moved = moved || !still(was.back(), pose);
        const scene::evaluation::Placed stood = shown.placed(item->id());
        placed[item->id()] = stood.solved ? stood : scene::evaluation::under(pose, parent);
        changes.push_back(*change);
    }
    if (!moved) {
        return boost::shared_ptr<Command>();
    }

    const boost::shared_ptr<Transform> command = boost::make_shared<Transform>(changes, "place");
    std::vector<scene::Pose> held;
    for (std::size_t index = 0; index < changes.size(); index++) {
        // what a curve does not drive is read from the item, and the placement from what was shown
        scene::Pose before = scene::pose(*changes[index].item);
        before.placement = was[index].placement;
        before.flat = was[index].flat;
        held.push_back(before);
    }
    command->redo();
    std::vector<Keyed::Change> keyed;
    keyed.reserve(changes.size());
    for (std::size_t index = 0; index < changes.size(); index++) {
        keyed.push_back({ .item = changes[index].item, .before = held[index], .after = scene::pose(*changes[index].item) });
    }
    return Keyed::record(scene, command, keyed);
}

};  // namespace v3d::editor::command
