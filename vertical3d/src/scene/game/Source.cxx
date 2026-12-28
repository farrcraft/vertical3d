/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Source.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/exchange/Skinned.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <set>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::game {

namespace {

/**
 * The world matrix of what is above an item that no joint is above, where the items hold it.
 **/
glm::mat4 heldAbove(const Scene& scene, const item::Item& item) {
    glm::mat4 made(1.0F);
    for (const boost::shared_ptr<item::Item>& above : std::views::reverse(scene.ancestors(item.id()))) {
        made = made * pose(*above).stands().matrix();
    }
    return made;
}

/**
 * Where an item rests from the joint it is under, or from the root with none.
 * @param parent the document id of that joint, or 0
 **/
v3d::type::Transform restOf(const Scene& scene, const item::Item& item, std::int64_t parent, const glm::mat4& root) {
    const v3d::type::Transform own = item.kind() == item::Item::Kind::Joint ? static_cast<const item::Joint&>(item).rest() : pose(item).stands();
    if (parent == 0) {
        const glm::mat4 above = heldAbove(scene, item);
        return above == root ? own : folded(glm::inverse(glm::dmat4(root)) * glm::dmat4(above) * glm::dmat4(own.matrix()));
    }
    glm::dmat4 made(own.matrix());
    bool between = false;
    for (const boost::shared_ptr<item::Item>& above : scene.ancestors(item.id())) {
        if (above->documentId() == parent) {
            break;
        }
        made = glm::dmat4(pose(*above).stands().matrix()) * made;
        between = true;
    }
    return between ? folded(made) : own;
}

};  // namespace

/**
 **/
bool Source::Joint::operator==(const Joint& other) const {
    return id == other.id && parent == other.parent && name == other.name && rest.position == other.rest.position &&
        rest.rotation == other.rest.rotation && rest.scale == other.rest.scale;
}

/**
 **/
Source Source::of(const Scene& scene, const std::set<std::int64_t>& joints) {
    /** A joint of the scene, the joints above it, and the topmost of them or itself. **/
    struct Found final {
        boost::shared_ptr<item::Item> item;
        std::int64_t parent = 0;
        std::int64_t top = 0;
        std::size_t depth = 0;
    };
    std::vector<Found> found;
    std::set<std::int64_t> tops;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        if (each->kind() != item::Item::Kind::Joint) {
            continue;
        }
        Found one{ .item = each, .top = each->documentId() };
        for (const boost::shared_ptr<item::Item>& above : scene.ancestors(each->id())) {
            if (above->kind() == item::Item::Kind::Joint) {
                one.parent = one.depth == 0 ? above->documentId() : one.parent;
                one.top = above->documentId();
                one.depth++;
            }
        }
        if (joints.contains(each->documentId())) {
            tops.insert(one.top);
        }
        found.push_back(std::move(one));
    }
    std::erase_if(found, [&tops](const Found& one) { return !tops.contains(one.top); });
    std::ranges::stable_sort(found, {}, &Found::depth);

    Source made;
    if (found.empty()) {
        return made;
    }
    const glm::mat4 above = heldAbove(scene, *found.front().item);
    // what is scaled to nothing cannot be measured from
    if (deform::finite(glm::inverse(glm::dmat4(above)))) {
        made.root = above;
    }
    made.joints.reserve(found.size() + 1);
    for (const Found& one : found) {
        made.joints.push_back({ .id = one.item->documentId(), .parent = one.parent, .name = one.item->name(),
            .rest = restOf(scene, *one.item, one.parent, made.root) });
    }
    return made;
}

/**
 **/
Source Source::of(const Scene& scene, const item::Mesh& mesh, const exchange::Skinned& skinned) {
    std::set<std::int64_t> joints;
    for (const exchange::Skinned::Joint& joint : skinned.joints) {
        joints.insert(joint.item);
    }
    Source made = of(scene, joints);
    made.binds = skinned.joints;
    const bool followed = std::ranges::none_of(skinned.influences, [](const auto& influences) { return influences.empty(); });
    if (followed) {
        return made;
    }
    std::int64_t parent = 0;
    for (const boost::shared_ptr<item::Item>& above : scene.ancestors(mesh.id())) {
        if (std::ranges::contains(made.joints, above->documentId(), &Joint::id)) {
            parent = above->documentId();
            break;
        }
    }
    made.joints.push_back({ .id = mesh.documentId(), .parent = parent, .name = mesh.name(), .rest = restOf(scene, mesh, parent, made.root) });
    made.binds.push_back({ .item = mesh.documentId() });
    return made;
}

/**
 **/
v3d::type::Transform folded(const glm::dmat4& matrix) {
    const deform::Split parts = deform::split(glm::dmat3(matrix));
    return { .position = glm::vec3(matrix[3]), .rotation = glm::quat(glm::normalize(glm::quat_cast(parts.turn))),
        .scale = glm::vec3(parts.stretch[0][0], parts.stretch[1][1], parts.stretch[2][2]) };
}

};  // namespace v3d::editor::scene::game
