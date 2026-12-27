/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bones.h"

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <limits>

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::skin {

/**
 **/
Bones::Bones(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation, const scene::item::Joint& joint) :
    start_(evaluation.placed(joint.id()).world[3]) {
    scene::Items beneath = scene.children(joint.id());
    for (std::size_t each = 0; each < beneath.size(); each++) {
        const boost::shared_ptr<scene::item::Item> item = beneath[each];
        if (item->kind() == scene::item::Item::Kind::Joint || item->kind() == scene::item::Item::Kind::Joint2D) {
            ends_.emplace_back(evaluation.placed(item->id()).world[3]);
        } else {
            const scene::Items under = scene.children(item->id());
            beneath.insert(beneath.end(), under.begin(), under.end());
        }
    }
    if (ends_.empty()) {
        ends_.emplace_back(evaluation.placed(joint.id()).world * glm::vec4(joint.tip(), 1.0F));
    }
}

/**
 **/
float Bones::distance(const glm::vec3& point) const {
    float least = std::numeric_limits<float>::infinity();
    for (const glm::vec3& end : ends_) {
        const glm::vec3 bone = end - start_;
        const float length = glm::dot(bone, bone);
        const float along = length > 0.0F ? glm::clamp(glm::dot(point - start_, bone) / length, 0.0F, 1.0F) : 0.0F;
        least = std::min(least, glm::distance(point, start_ + (bone * along)));
    }
    return least;
}

};  // namespace v3d::editor::command::skin
