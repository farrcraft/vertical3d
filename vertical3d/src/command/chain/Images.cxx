/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Images.h"

#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Copy.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Joints.h"
#include "Mirror.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::chain {

namespace {

namespace flat = scene::item::flat;
using scene::evaluation::Placed;
using scene::item::Item;
using scene::item::Joint;

/**
 * The same way along the other direction of an axis.
 **/
Joint::Axis reversed(Joint::Axis axis) {
    switch (axis) {
        case Joint::Axis::X:
            return Joint::Axis::MinusX;
        case Joint::Axis::Y:
            return Joint::Axis::MinusY;
        case Joint::Axis::Z:
            return Joint::Axis::MinusZ;
        case Joint::Axis::MinusX:
            return Joint::Axis::X;
        case Joint::Axis::MinusY:
            return Joint::Axis::Y;
        case Joint::Axis::MinusZ:
            break;
    }
    return Joint::Axis::Z;
}

/**
 * A matrix that turns the sign of what each of its columns gives.
 **/
glm::mat4 signs(const glm::vec3& each) {
    glm::mat4 made(1.0F);
    for (glm::length_t axis = 0; axis < 3; axis++) {
        made[axis][axis] = each[axis];
    }
    return made;
}

};  // namespace

/**
 **/
Images::Images(const scene::Scene& scene, Across across) :
    scene_(scene),
    shown_(scene.evaluate()) {
    glm::vec3 plane(1.0F);
    plane[static_cast<glm::length_t>(across)] = -1.0F;
    plane_ = signs(plane);
}

/**
 **/
std::expected<boost::shared_ptr<Item>, v3d::type::Failure> Images::of(const boost::shared_ptr<Item>& top) {
    const boost::shared_ptr<Item> parent = beside(scene_.parent(top->id()));
    const std::optional<Placed> above = parent ? std::optional(atRest(*parent)) : std::nullopt;
    const glm::mat4 space = spaceOf(*top);
    for (const boost::shared_ptr<Item>& each : branch(scene_, top)) {
        const boost::shared_ptr<Item> held = each == top ? parent : imageAbove(*each);
        const std::optional<Placed> under = each == top ? above : std::optional(placed_.at(held->id()));
        const std::expected<boost::shared_ptr<Item>, v3d::type::Failure> made = image(*each, space, held, under ? &*under : nullptr);
        if (!made) {
            return made;
        }
        entries_.push_back({ .item = *made, .parent = held });
        images_[each->id()] = *made;
        placed_[(*made)->id()] = scene::evaluation::under(scene::pose(**made), under ? &*under : nullptr);
    }
    return images_.at(top->id());
}

/**
 **/
const std::vector<Insert::Entry>& Images::entries() const noexcept {
    return entries_;
}

/**
 **/
boost::shared_ptr<Item> Images::imageOf(const Item& item) const {
    const auto found = images_.find(item.id());
    return found == images_.end() ? nullptr : found->second;
}

/**
 **/
glm::mat4 Images::across(const Item& joint) const {
    const glm::mat4 space = spaceOf(joint);
    return space * plane_ * glm::inverse(space);
}

/**
 **/
Placed Images::atRest(const Item& item) const {
    const boost::shared_ptr<Item> parent = scene_.parent(item.id());
    const std::optional<Placed> above = parent ? std::optional(atRest(*parent)) : std::nullopt;
    scene::Pose pose = shown_.pose(item);
    if (pose.flat) {
        pose.flat->own = {};
    } else if (pose.rest) {
        pose.placement = {};
    }
    return scene::evaluation::under(pose, above ? &*above : nullptr);
}

/**
 **/
glm::mat4 Images::spaceOf(const Item& joint) const {
    const Placed placed = atRest(joint);
    if (placed.flat) {
        return placed.flat->space;
    }
    glm::mat4 space = placed.parent;
    for (const boost::shared_ptr<Item>& each : scene_.ancestors(joint.id())) {
        space = each->kind() == joint.kind() ? atRest(*each).parent : space;
    }
    return space;
}

/**
 **/
boost::shared_ptr<Item> Images::beside(const boost::shared_ptr<Item>& parent) const {
    const std::optional<std::string> opposite = isJoint(parent) ? v3d::brep::weight::oppositeOf(parent->name()) : std::nullopt;
    const boost::shared_ptr<Item> found = opposite ? scene_.named(*opposite) : nullptr;
    return found && found->kind() == parent->kind() && scene::figureWith(scene_, found) == scene::figureWith(scene_, parent) ? found : parent;
}

/**
 **/
boost::shared_ptr<Item> Images::imageAbove(const Item& joint) const {
    for (const boost::shared_ptr<Item>& each : scene_.ancestors(joint.id())) {
        if (const auto found = images_.find(each->id()); found != images_.end()) {
            return found->second;
        }
    }
    return nullptr;
}

/**
 **/
std::expected<boost::shared_ptr<Item>, v3d::type::Failure> Images::image(const Item& joint, const glm::mat4& space,
    const boost::shared_ptr<Item>& above, const Placed* under) const {
    boost::shared_ptr<Item> made = scene::item::copyOf(joint);
    made->name(v3d::brep::weight::oppositeOf(joint.name()).value_or(joint.name()));
    const boost::shared_ptr<Item> parent = scene_.parent(joint.id());
    const auto imaged = parent ? images_.find(parent->id()) : images_.end();
    // directly beneath the image of what the joint is directly beneath, the numbers are the same
    // but for their signs
    const bool within = imaged != images_.end() && imaged->second == above;
    const glm::mat4 volume = glm::inverse(space);
    const glm::mat4 stood = atRest(joint).world;
    if (const boost::shared_ptr<flat::Joint> image = scene::item::as<flat::Joint>(made)) {
        image->givenName(v3d::brep::weight::oppositeOf(image->givenName()).value_or(image->givenName()));
        flat::Pose pose{ .rest = image->pose().rest, .inherit = image->pose().inherit };
        if (within && pose.inherit == flat::Inherit::Normal) {
            pose.rest.translation.y = -pose.rest.translation.y;
            pose.rest.rotation = -pose.rest.rotation;
            pose.rest.shear = -pose.rest.shear;
            image->pose(pose);
            return made;
        }
        pose.rest.rotation = -pose.rest.rotation;
        pose.rest.shear = -pose.rest.shear;
        image->pose(pose);
        return put(made, space * plane_ * volume * stood * signs({ 1.0F, -1.0F, 1.0F }), under);
    }
    const boost::shared_ptr<Joint> image = scene::item::as<Joint>(made);
    image->axis(reversed(image->axis()));
    image->placement({});
    if (within) {
        v3d::type::Transform rest = image->rest();
        rest.position = -rest.position;
        image->rest(rest);
        return made;
    }
    return put(made, space * plane_ * volume * stood * signs(glm::vec3(-1.0F)), under);
}

/**
 **/
std::expected<boost::shared_ptr<Item>, v3d::type::Failure> Images::put(const boost::shared_ptr<Item>& image, const glm::mat4& world, const Placed* under) {
    const float volume = glm::determinant(glm::mat3(world));
    if (!std::isfinite(volume) || volume == 0.0F || (under != nullptr && glm::determinant(glm::mat3(under->world)) == 0.0F)) {
        return v3d::type::fail(image->name() + " cannot be made, since a joint or an item above it is scaled to nothing");
    }
    stand(image.get(), movedUnder(*image, scene::pose(*image), world, under));
    return image;
}

};  // namespace v3d::editor::command::chain
