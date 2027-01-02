/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Walk.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <expected>
#include <optional>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::command::chain {

namespace {

using scene::evaluation::Placed;

/**
 * Whether two matrices are the same but for rounding, beside the size of what they hold.
 **/
template <typename Matrix>
bool close(const Matrix& first, const Matrix& second) {
    constexpr float ROUNDING = 1e-6F;
    float largest = 1.0F;
    float apart = 0.0F;
    for (glm::length_t column = 0; column < Matrix::length(); column++) {
        for (glm::length_t row = 0; row < Matrix::col_type::length(); row++) {
            largest = std::max({ largest, std::abs(first[column][row]), std::abs(second[column][row]) });
            apart = std::max(apart, std::abs(first[column][row] - second[column][row]));
        }
    }
    return apart <= ROUNDING * largest;
}

/**
 * Whether an item stands where it stood, as what follows it sees.
 **/
bool still(const Placed& before, const Placed& after) {
    return before.flat && after.flat ? close(before.flat->joint, after.flat->joint) : close(before.world, after.world);
}

/**
 * Whether what puts a joint somewhere is a rest it can have. Any other item has none.
 **/
bool valid(const Stand& stand) {
    return stand.flat ? scene::item::flat::valid(stand.flat->rest) : !stand.rest || scene::item::Joint::valid(*stand.rest);
}

/**
 * Whether two Stands put an item in the same place.
 **/
bool alike(const Stand& first, const Stand& second) {
    if (first.flat && second.flat) {
        return same(first.flat->rest, second.flat->rest);
    }
    return same(first.placement, second.placement) && (!first.rest || !second.rest || same(*first.rest, *second.rest));
}

/**
 * An item's pose once it has what a Stand holds of its rest or its placement.
 **/
scene::Pose given(scene::Pose pose, const Stand& stand) {
    if (pose.flat && stand.flat) {
        pose.flat->rest = stand.flat->rest;
    } else if (pose.rest) {
        pose.rest = stand.rest;
    } else {
        pose.placement = stand.placement;
    }
    return pose;
}

/**
 * What a joint has of its bone once it has what a Move gives. One that has no axis gets none.
 **/
Walk::Shape shaped(const Walk::Shape& was, const Walk::Move& move) {
    return { .axis = was.axis && move.axis ? move.axis : was.axis, .length = was.length && move.length ? move.length : was.length };
}

};  // namespace

/**
 **/
Walk::Walk(const scene::Scene& scene, const std::vector<Move>& moves) :
    scene_(scene),
    moves_(moves),
    shown_(scene::evaluation::unsolved(scene, scene.evaluate())) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Walk::from(const boost::shared_ptr<scene::item::Item>& top) {
    const boost::shared_ptr<scene::item::Item> parent = scene_.parent(top->id());
    std::vector<Visit> left{ { .item = top, .above = parent ? std::optional(shown_.placed(parent->id())) : std::nullopt } };
    while (!left.empty()) {
        const Visit visit = std::move(left.back());
        left.pop_back();
        if (std::expected<void, v3d::type::Failure> checked = come(visit, &left); !checked) {
            return checked;
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Walk::come(const Visit& visit, std::vector<Visit>* left) {
    const scene::item::Item& item = *visit.item;
    const auto found = std::ranges::find(moves_, visit.item, &Move::item);
    const Move* const move = found == moves_.end() ? nullptr : &*found;
    const Placed before = shown_.placed(item.id());
    std::optional<glm::mat4> target = visit.stays ? std::optional(before.world) : std::nullopt;
    if (move != nullptr && move->world) {
        target = move->world;
    }

    Entry entry{ .item = visit.item, .before = standOf(item), .after = standOf(item), .was = shapeOf(item), .becomes = shapeOf(item) };
    scene::Pose pose = shown_.pose(item);
    const Placed* const above = visit.above ? &*visit.above : nullptr;
    if (target) {
        entry.after = movedUnder(item, pose, *target, above);
        if (!valid(entry.after) || !whole(*target)) {
            return v3d::type::fail(item.name() + " cannot stand there, since it or an item above it is scaled to nothing");
        }
        pose = given(pose, entry.after);
    }
    if (move != nullptr) {
        entry.becomes = shaped(entry.was, *move);
    }
    if (entry.becomes != entry.was || !alike(entry.before, entry.after)) {
        entries_.push_back(entry);
    }

    const Placed after = scene::evaluation::under(pose, above);
    const bool moves = !still(before, after);
    const bool bone = item.kind() == scene::item::Item::Kind::Joint || item.kind() == scene::item::Item::Kind::Joint2D;
    if (moves && bone) {
        moved_.push_back({ .from = visit.item, .to = visit.item, .before = before, .after = after });
    }
    const bool leaves = move != nullptr && move->world ? !move->beneath : visit.stays;
    for (const boost::shared_ptr<scene::item::Item>& child : scene_.children(item.id())) {
        left->push_back({ .item = child, .above = after, .stays = leaves && !close(before.world, after.world) });
    }
    return {};
}

/**
 **/
const std::vector<Walk::Entry>& Walk::entries() const noexcept {
    return entries_;
}

/**
 **/
const std::vector<Walk::Moved>& Walk::moved() const noexcept {
    return moved_;
}

/**
 **/
bool Walk::matching(const glm::mat4& first, const glm::mat4& second) {
    return close(first, second);
}

/**
 **/
bool Walk::whole(const glm::mat4& matrix) {
    const float volume = glm::determinant(glm::mat3(matrix));
    return std::isfinite(volume) && volume != 0.0F;
}

/**
 **/
Walk::Shape Walk::shapeOf(const scene::item::Item& item) {
    if (const auto* const joint = dynamic_cast<const scene::item::Joint*>(&item)) {
        return { .axis = joint->axis(), .length = joint->length() };
    }
    if (const auto* const bone = dynamic_cast<const scene::item::Bone*>(&item)) {
        return { .length = bone->length() };
    }
    return {};
}

};  // namespace v3d::editor::command::chain
