/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Translation.h"

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/interchange/mesh/Influence.h>
#include <api/model/Model.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "Source.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::scene::game {

namespace {

/**
 * How many influences an engine's vertex has.
 **/
constexpr glm::length_t MOST = decltype(v3d::model::Model::Influence::weights)::length();

/**
 * Where an evaluation has a joint from the one it is under.
 * @param parent the document id of that joint
 **/
v3d::type::Transform fromJoint(const Scene& scene, const evaluation::Evaluation& evaluation, const item::Item& item, std::int64_t parent) {
    glm::dmat4 made(evaluation.placed(item.id()).local);
    bool between = false;
    for (const boost::shared_ptr<item::Item>& above : scene.ancestors(item.id())) {
        if (above->documentId() == parent) {
            break;
        }
        made = glm::dmat4(evaluation.placed(above->id()).local) * made;
        between = true;
    }
    return between ? folded(made) : evaluation.pose(item).stands();
}

/**
 * Where an evaluation has a joint with none above it, from the skeleton's root.
 **/
v3d::type::Transform fromRoot(const evaluation::Evaluation& evaluation, const item::Item& item, const glm::mat4& root) {
    const evaluation::Placed placed = evaluation.placed(item.id());
    return placed.parent == root ? evaluation.pose(item).stands() : folded(glm::inverse(glm::dmat4(root)) * glm::dmat4(placed.world));
}

};  // namespace

/**
 **/
std::expected<Translation, v3d::type::Failure> Translation::of(const Source& source) {
    Translation made;
    made.skeleton.root = source.root;
    std::map<std::int64_t, std::int32_t> places;
    if (source.joints.size() + source.binds.size() > std::numeric_limits<std::uint16_t>::max()) {
        return v3d::type::fail("it has " + std::to_string(source.joints.size()) + " joints, which is more than a game can number");
    }
    for (const Source::Joint& joint : source.joints) {
        const auto parent = places.find(joint.parent);
        if (joint.parent != 0 && parent == places.end()) {
            return v3d::type::fail("joint " + joint.name + " is before the joint it is under");
        }
        places.emplace(joint.id, static_cast<std::int32_t>(made.items.size()));
        made.items.push_back(joint.id);
        made.skeleton.joints.push_back({ .name = joint.name, .parent = joint.parent == 0 ? -1 : parent->second, .translation = joint.rest.position,
            .rotation = joint.rest.rotation, .scale = joint.rest.scale });
    }
    std::vector<bool> named(made.items.size(), false);
    for (const Source::Bind& bind : source.binds) {
        const auto found = places.find(bind.item);
        if (found == places.end()) {
            return v3d::type::fail("a bind names item " + std::to_string(bind.item) + ", which is not among the joints");
        }
        std::size_t place = static_cast<std::size_t>(found->second);
        if (named[place]) {
            made.skeleton.joints.push_back({ .name = made.skeleton.joints[place].name, .parent = found->second });
            made.items.push_back(bind.item);
            place = made.items.size() - 1;
        } else {
            named[place] = true;
        }
        made.skeleton.joints[place].inverseBind = bind.matrix;
        made.bound.push_back(static_cast<std::uint16_t>(place));
    }
    return made;
}

/**
 **/
v3d::animation::Pose Translation::pose(const Scene& scene, const evaluation::Evaluation& evaluation) const {
    v3d::animation::Pose posed = v3d::animation::rest(skeleton);
    std::unordered_map<std::int64_t, boost::shared_ptr<item::Item>> documents;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        documents.emplace(each->documentId(), each);
    }
    for (std::size_t place = 0; place < items.size(); place++) {
        const auto item = documents.find(items[place]);
        const std::int32_t above = skeleton.joints[place].parent;
        const std::int64_t parent = above < 0 ? 0 : items[static_cast<std::size_t>(above)];
        // the second of a joint bound at two poses is under the first, and stands where it does
        if (item == documents.end() || parent == items[place]) {
            continue;
        }
        const v3d::type::Transform stands = parent == 0 ? fromRoot(evaluation, *item->second, skeleton.root) :
            fromJoint(scene, evaluation, *item->second, parent);
        posed.joints[place] = { .translation = stands.position, .rotation = stands.rotation, .scale = stands.scale };
    }
    return posed;
}

/**
 **/
std::vector<v3d::model::Model::Influence> Translation::influences(const std::vector<v3d::interchange::mesh::Influences>& influences) const {
    std::vector<v3d::model::Model::Influence> made(influences.size());
    for (std::size_t point = 0; point < influences.size(); point++) {
        const v3d::interchange::mesh::Influences kept = v3d::interchange::mesh::largest(influences[point], static_cast<std::size_t>(MOST));
        for (std::size_t each = 0; each < kept.size(); each++) {
            made[point].joints[static_cast<glm::length_t>(each)] = bound[kept[each].joint];
            made[point].weights[static_cast<glm::length_t>(each)] = kept[each].weight;
        }
        if (kept.empty() && !bound.empty()) {
            made[point].joints[0] = bound.back();
            made[point].weights[0] = 1.0F;
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::game
