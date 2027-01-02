/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bones.h"

#include <api/brep/weight/Bones.h>
#include <vertical3d/src/command/figure/bone/Length.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::skin {

namespace {

using figure::bone::Length;

/**
 * Where the origin of what stands beneath a joint is in the joint's own space.
 *
 * Two 2D joints of one figure are measured in its plane, so nothing that places the figure counts.
 **/
glm::dvec4 from(const scene::evaluation::Placed& joint, const scene::evaluation::Placed& beneath) {
    if (joint.flat && beneath.flat && joint.flat->space == beneath.flat->space) {
        return glm::inverse(glm::dmat4(scene::item::flat::inSpace(joint.flat->joint))) * glm::dmat4(scene::item::flat::inSpace(beneath.flat->joint))[3];
    }
    return glm::inverse(glm::dmat4(joint.world)) * glm::dmat4(beneath.world)[3];
}

};  // namespace

/**
 **/
std::vector<v3d::brep::weight::Bones::Segment> bones(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation,
    const scene::deform::Skinning& skinning, const scene::deform::Skinning::Bind& bind) {
    std::vector<v3d::brep::weight::Bones::Segment> made;
    const auto found = std::ranges::find_if(scene.items(), [&bind](const auto& each) { return each->documentId() == bind.joint; });
    const boost::shared_ptr<scene::item::Bone> joint = found == scene.items().end() ? nullptr : Length::boneOf(*found);
    if (!joint) {
        return made;
    }
    const glm::dmat4 toMesh = glm::inverse(glm::dmat4(bind.matrix));
    const glm::vec3 start(toMesh[3]);

    scene::Items beneath = scene.children(joint->id());
    for (std::size_t each = 0; each < beneath.size(); each++) {
        const boost::shared_ptr<scene::item::Item> item = beneath[each];
        if (!Length::boneOf(item)) {
            const scene::Items under = scene.children(item->id());
            beneath.insert(beneath.end(), under.begin(), under.end());
            continue;
        }
        const auto held = std::ranges::find(skinning.binds, item->documentId(), &scene::deform::Skinning::Bind::joint);
        const glm::dvec4 end = held == skinning.binds.end() ?
            toMesh * from(evaluation.placed(joint->id()), evaluation.placed(item->id())) : glm::inverse(glm::dmat4(held->matrix))[3];
        made.push_back({ .start = start, .end = glm::vec3(end) });
    }
    if (made.empty()) {
        made.push_back({ .start = start, .end = glm::vec3(toMesh * glm::dvec4(joint->tip(), 1.0)) });
    }
    return made;
}

};  // namespace v3d::editor::command::skin
