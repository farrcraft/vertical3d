/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Automatic.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Automatic.h>
#include <api/brep/weight/Bones.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Weighed.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <unordered_map>
#include <vector>

#include "Bones.h"
#include "Held.h"
#include "Shares.h"
#include "Weighed.h"
#include "Weighing.h"

namespace v3d::editor::command::skin {

using scene::deform::Skinning;
using v3d::brep::Index;
using v3d::brep::weight::Influences;

/**
 **/
std::expected<Weighed, v3d::type::Failure> weighByJoints(v3d::brep::BRep* geometry, const scene::Scene& scene, const Skinning& skinning,
    const Weighing& weighing) {
    if (skinning.binds.empty()) {
        return v3d::type::fail("the skin follows no joint");
    }
    const std::expected<Shares, v3d::type::Failure> shares = Shares::of(*geometry, skinning, weighing);
    if (!shares) {
        return std::unexpected(shares.error());
    }
    const scene::evaluation::Evaluation evaluation = scene.evaluate();
    std::vector<v3d::brep::weight::Bones> joints;
    joints.reserve(shares->followers().size());
    std::unordered_map<Index, std::string> names;
    for (const Shares::Follower& follower : shares->followers()) {
        const Skinning::Bind& bind = *std::ranges::find(skinning.binds, follower.joint, &Skinning::Bind::joint);
        joints.push_back({ .group = follower.groups.front(), .segments = bones(scene, evaluation, skinning, bind) });
        const auto joint = std::ranges::find_if(scene.items(), [&bind](const auto& each) { return each->documentId() == bind.joint; });
        names[follower.groups.front()] = joint == scene.items().end() ? bind.group : (*joint)->name();
    }
    std::vector<Index> locked;
    locked.reserve(weighing.locked.size());
    for (const std::string& group : weighing.locked) {
        locked.push_back(*v3d::brep::weight::groupNamed(*geometry, group));
    }

    const auto* const lists = geometry->attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    const std::vector<Influences> held = lists == nullptr ? std::vector<Influences>(geometry->vertexCount()) : *lists;
    const std::expected<v3d::brep::weight::Weighed, v3d::type::Failure> done =
        v3d::brep::weight::automatic(*geometry, weighing.points, joints, weighing.spread, locked);
    if (!done) {
        return std::unexpected(done.error());
    }
    auto* const made = geometry->attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    if (made != nullptr) {
        std::vector<bool> reached(geometry->vertexCount(), false);
        for (const Index point : weighing.points) {
            reached[point] = true;
        }
        for (const Index point : done->unweighed) {
            reached[point] = false;
        }
        for (std::size_t point = 0; point < reached.size(); point++) {
            if (reached[point]) {
                (*made)[point] = shares->share(held[point], (*made)[point]);
            }
        }
    }
    Weighed result{ .weighed = weighing.points.size() - done->unweighed.size(), .unreached = done->unweighed.size() };
    result.outside.reserve(done->outside.size());
    for (const Index group : done->outside) {
        result.outside.push_back(names.at(group));
    }
    return result;
}

/**
 **/
weight::Change::Made automatic(const Deform::Subject& subject, const Weighing& weighing) {
    std::string trouble;
    weight::Change::Made made = weight::Change::make({ .scene = subject.scene, .mesh = subject.mesh }, "weigh by joints",
        [&](v3d::brep::BRep* geometry) -> std::expected<std::string, v3d::type::Failure> {
            const auto skin = skinNamed(*subject.mesh, subject.deformer);
            if (!skin) {
                return std::unexpected(skin.error());
            }
            const std::expected<Weighed, v3d::type::Failure> done = weighByJoints(geometry, *subject.scene, (*skin)->skinning, weighing);
            if (!done) {
                return std::unexpected(done.error());
            }
            trouble = done->trouble();
            if (done->weighed == 0) {
                return v3d::type::fail("no vertex could be weighed" + trouble);
            }
            return "weighed " + document::counted(done->weighed, "vertex", "vertices") + " of " + subject.mesh->name() + " by joints";
        });
    if (made) {
        (*made)->also(trouble);
    }
    return made;
}

};  // namespace v3d::editor::command::skin
