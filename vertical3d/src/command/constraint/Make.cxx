/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Make.h"

#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Transform.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/chain/Joints.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/Together.h>
#include <vertical3d/src/scene/constraint/Aim.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Ik.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Parent.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <expected>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

#include "Change.h"
#include "Names.h"
#include "Ready.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::constraint {

namespace {

using scene::constraint::Constraint;
using scene::constraint::Kind;
using Numbers = std::expected<Kind::Numbers, v3d::type::Failure>;

constexpr const char* NAME = "add constraint";

/**
 * The inverse of a place, or why it has none.
 * @param called the item that is there
 **/
std::expected<glm::dmat4, v3d::type::Failure> backFrom(const glm::mat4& world, const std::string& called) {
    const glm::dmat4 back = glm::inverse(glm::dmat4(world));
    if (!scene::deform::finite(back)) {
        return v3d::type::fail(std::string(NAME) + ": " + called + " is scaled to nothing, so nothing can be measured from it");
    }
    return back;
}

/**
 * Hold three numbers of one group.
 **/
void hold(Kind::Numbers* numbers, const std::string& group, const glm::vec3& value) {
    (*numbers)[group + ".x"] = value.x;
    (*numbers)[group + ".y"] = value.y;
    (*numbers)[group + ".z"] = value.z;
}

/**
 * A turn as it is seen through a scale, whose negative axes mirror it.
 **/
glm::quat mirrored(const glm::quat& turn, const glm::vec3& scale) {
    const glm::vec3 side(std::copysign(1.0F, scale.x), std::copysign(1.0F, scale.y), std::copysign(1.0F, scale.z));
    return { turn.w, turn.x * side.y * side.z, turn.y * side.x * side.z, turn.z * side.x * side.y };
}

/**
 * The numbers of a parent or of a point, with the offset that leaves the item where it is.
 **/
Numbers offset(const scene::evaluation::Evaluation& shown, const Wanted& wanted, const scene::item::Item& item) {
    const glm::mat4 target = shown.placed(wanted.target->id()).world;
    return backFrom(target, wanted.target->name()).transform([&](const glm::dmat4& back) {
        // the engine takes the matrices apart, so that what it puts together again is the same
        v3d::animation::Skeleton skeleton;
        skeleton.joints.resize(2);
        v3d::animation::Solved solved;
        solved.start(skeleton, v3d::animation::Pose());
        solved.place(0, shown.placed(item.id()).world);
        solved.place(1, target);
        using v3d::animation::constraint::Transform;
        const v3d::animation::Pose::Joint own = Transform::placeOf(solved, 0, v3d::animation::constraint::Space::World);
        const v3d::animation::Pose::Joint followed = Transform::placeOf(solved, 1, v3d::animation::constraint::Space::World);
        Kind::Numbers numbers;
        hold(&numbers, "offset.translation", glm::vec3(back * glm::dvec4(glm::dvec3(own.translation), 1.0)));
        if (wanted.follow != Follow::Point) {
            const glm::quat turn = mirrored(glm::normalize(glm::conjugate(followed.rotation) * own.rotation), followed.scale);
            hold(&numbers, "offset.rotation", scene::eulerNear(turn, glm::vec3(0.0F), scene::item::Item::Order::XYZ));
            hold(&numbers, "offset.scale", own.scale / followed.scale);
        }
        return numbers;
    });
}

/**
 * The numbers of an aim that points a direction at its target.
 * @param axis the direction, in the item's own space and with a length of 1
 **/
Kind::Numbers pointing(const glm::vec3& axis) {
    // a top that runs along the axis could not be turned to face a pole
    constexpr float ALONG = 0.9F;
    glm::vec3 up(0.0F, 1.0F, 0.0F);
    if (std::abs(glm::dot(axis, up)) > ALONG) {
        up = glm::vec3(0.0F, 0.0F, 1.0F);
    }
    Kind::Numbers numbers;
    hold(&numbers, "axis", axis);
    hold(&numbers, "up", up);
    return numbers;
}

/**
 * The numbers of an aim: with snap its item's own axis, and otherwise the way to the target as the
 * two stand. An item that stands on its target has no way to it, and has its own axis too.
 **/
Numbers aimed(const scene::evaluation::Evaluation& shown, const Wanted& wanted, const scene::item::Item& item) {
    const auto* const joint = dynamic_cast<const scene::item::Joint*>(&item);
    Kind::Numbers own = pointing(joint == nullptr ? glm::vec3(0.0F, 0.0F, -1.0F) : scene::item::along(joint->axis()));
    if (wanted.snap) {
        return own;
    }
    const glm::dvec3 target(shown.placed(wanted.target->id()).world[3]);
    return backFrom(shown.placed(item.id()).world, item.name()).transform([&](const glm::dmat4& back) {
        const glm::dvec3 way(back * glm::dvec4(target, 1.0));
        const double length = glm::length(way);
        return length > std::numeric_limits<float>::epsilon() ? pointing(glm::vec3(way / length)) : own;
    });
}

/**
 * One constraint for each item, or the first refusal.
 **/
std::expected<std::vector<Constraint>, v3d::type::Failure> eachOf(const scene::evaluation::Evaluation& shown, const Wanted& wanted) {
    const bool aims = wanted.follow == Follow::Aim;
    const bool point = wanted.follow == Follow::Point;
    std::vector<Constraint> made;
    for (const boost::shared_ptr<scene::item::Item>& item : wanted.items) {
        Numbers numbers;
        if (aims) {
            numbers = aimed(shown, wanted, *item);
        } else if (!wanted.snap) {
            numbers = offset(shown, wanted, *item);
        }
        if (!numbers) {
            return std::unexpected(numbers.error());
        }
        if (point) {
            (*numbers)["weight.rotation"] = 0.0F;
            hold(&*numbers, "weight.scale", glm::vec3(0.0F));
        }
        const std::string title = !wanted.name.empty() || !point ? wanted.name : "Point";
        made.push_back({ .name = title, .kind = scene::constraint::kindNamed(aims ? scene::constraint::Aim::NAME : scene::constraint::Parent::NAME),
            .numbers = *numbers, .items = { item->documentId() }, .target = wanted.target->documentId() });
    }
    return made;
}

/**
 * Put a change in the form a document takes.
 **/
Ready readyFrom(const boost::shared_ptr<Change>& change) {
    return { .command = change, .said = change->said() };
}

/**
 * Whether the end of a chain is on a target already, to within the tolerance the engine solves to.
 **/
bool reached(const glm::vec3& end, const glm::vec3& target) {
    constexpr float NEAR = 1e-5F;
    return glm::distance(end, target) <= NEAR * std::max(1.0F, glm::length(end));
}

/**
 * An ik over every item, which follows the target, or a group beneath it at the chain's end.
 **/
std::expected<Ready, v3d::type::Failure> chained(const boost::shared_ptr<scene::Scene>& scene, const Wanted& wanted) {
    Constraint constraint{ .name = wanted.name, .kind = scene::constraint::kindNamed(scene::constraint::Ik::NAME), .target = wanted.target->documentId() };
    const scene::Items joints = chain::downward(*scene, wanted.items);
    std::ranges::transform(joints, std::back_inserter(constraint.items), [](const boost::shared_ptr<scene::item::Item>& each) { return each->documentId(); });
    // the scene is asked about the target itself, since it allows one that is not there yet
    const scene::constraint::List list = scene->constraints();
    Constraint asked = constraint;
    asked.id = scene->nextDocumentId();
    asked.name = available(list, wanted.name.empty() ? asked.kind->title() : wanted.name);
    scene::constraint::List all = list;
    all.add(asked);
    if (const auto allowed = scene->constrainable(all); !allowed) {
        return v3d::type::fail(std::string(NAME) + ": " + allowed.error().reason);
    }

    const scene::evaluation::Evaluation shown = scene->evaluate();
    const glm::mat4 target = shown.placed(wanted.target->id()).world;
    const boost::shared_ptr<scene::item::Joint> last = scene::item::as<scene::item::Joint>(joints.back());
    const glm::vec3 end(shown.placed(last->id()).world * glm::vec4(last->tip(), 1.0F));
    if (wanted.snap || reached(end, glm::vec3(target[3]))) {
        return Change::add(scene, { constraint }).transform(readyFrom);
    }
    const auto back = backFrom(target, wanted.target->name());
    if (!back) {
        return std::unexpected(back.error());
    }
    const boost::shared_ptr<scene::item::Group> handle = boost::make_shared<scene::item::Group>();
    handle->name(scene->available(asked.name + " Target", *handle));
    handle->placement({ .position = glm::vec3(*back * glm::dvec4(glm::dvec3(end), 1.0)) });
    handle->documentId(scene->nextDocumentId());
    scene->nextDocumentId(handle->documentId() + 1);
    constraint.target = handle->documentId();
    return Change::add(scene, { constraint }).transform([&](const boost::shared_ptr<Change>& change) {
        return Ready{ .command = boost::make_shared<Together>(NAME, std::vector<boost::shared_ptr<Command>>{
            boost::make_shared<Create>(scene, handle, "group", wanted.target), change }),
            .said = change->said() + ", which follows the new group " + handle->name() + " beneath " + wanted.target->name() };
    });
}

};  // namespace

/**
 **/
std::expected<Ready, v3d::type::Failure> make(const boost::shared_ptr<scene::Scene>& scene, const Wanted& wanted) {
    if (wanted.items.empty() || !wanted.target) {
        return v3d::type::fail(std::string(NAME) + (wanted.target ? ": an item to pose is given" : ": a target is given for the items to follow"));
    }
    if (wanted.follow == Follow::Ik) {
        return chained(scene, wanted);
    }
    return eachOf(scene->evaluate(), wanted).and_then([&](const std::vector<Constraint>& made) { return Change::add(scene, made).transform(readyFrom); });
}

};  // namespace v3d::editor::command::constraint
