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
#include <api/brep/weight/Part.h>
#include <api/brep/weight/Spread.h>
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
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Bones.h"
#include "Held.h"
#include "Shares.h"
#include "Weighed.h"
#include "Weighing.h"

#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::command::skin {

using scene::deform::Skinning;
using v3d::brep::Index;
using v3d::brep::weight::Influences;

namespace {

/**
 * The binds of every piece in the space the pieces share, each joint once. The pieces were bound in
 * one place, so any bind of a joint says where it was.
 **/
Skinning together(const std::vector<Piece>& pieces) {
    Skinning made;
    for (const Piece& piece : pieces) {
        const bool moved = piece.placed != glm::mat4(1.0F);
        for (Skinning::Bind bind : piece.skinning.binds) {
            if (pieces.size() > 1 && std::ranges::find(made.binds, bind.joint, &Skinning::Bind::joint) != made.binds.end()) {
                continue;
            }
            bind.matrix = moved ? bind.matrix * glm::inverse(piece.placed) : bind.matrix;
            made.binds.push_back(bind);
        }
    }
    return made;
}

/**
 * The weights each point of a geometry has.
 **/
std::vector<Influences> heldOf(const v3d::brep::BRep& geometry) {
    const auto* const lists = geometry.attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    return lists == nullptr ? std::vector<Influences>(geometry.vertexCount()) : *lists;
}

/**
 * Share the weight each joint gave among the groups that follow it, at the points reached.
 * @param held the weights of each point from before
 **/
void share(const Piece& piece, const Shares& shares, const std::vector<Influences>& held, const std::vector<Index>& unweighed) {
    auto* const made = piece.geometry->attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
    if (made == nullptr) {
        return;
    }
    std::vector<bool> reached(piece.geometry->vertexCount(), false);
    for (const Index point : piece.weighing.points) {
        reached[point] = true;
    }
    for (const Index point : unweighed) {
        reached[point] = false;
    }
    for (std::size_t point = 0; point < reached.size(); point++) {
        if (reached[point]) {
            (*made)[point] = shares.share(held[point], (*made)[point]);
        }
    }
}

};  // namespace

/**
 **/
std::expected<std::vector<Weighed>, v3d::type::Failure> weighByJoints(const std::vector<Piece>& pieces, const scene::Scene& scene,
    const v3d::brep::weight::Spread& spread) {
    std::vector<Shares> shares;
    std::vector<std::vector<Influences>> held;
    std::vector<std::int64_t> joints;
    for (const Piece& piece : pieces) {
        if (piece.skinning.binds.empty()) {
            return v3d::type::fail("the skin follows no joint");
        }
        const std::expected<Shares, v3d::type::Failure> own = Shares::of(*piece.geometry, piece.skinning, piece.weighing);
        if (!own) {
            return std::unexpected(own.error());
        }
        for (const Shares::Follower& follower : own->followers()) {
            if (std::ranges::find(joints, follower.joint) == joints.end()) {
                joints.push_back(follower.joint);
            }
        }
        shares.push_back(*own);
        held.push_back(heldOf(*piece.geometry));
    }
    const Skinning whole = together(pieces);
    const scene::evaluation::Evaluation evaluation = scene.evaluate();
    std::vector<std::vector<v3d::brep::weight::Bones::Segment>> segments;
    std::vector<std::string> names;
    for (const std::int64_t joint : joints) {
        const Skinning::Bind& bind = *std::ranges::find(whole.binds, joint, &Skinning::Bind::joint);
        segments.push_back(bones(scene, evaluation, whole, bind));
        const auto item = std::ranges::find_if(scene.items(), [joint](const auto& each) { return each->documentId() == joint; });
        names.push_back(item == scene.items().end() ? bind.group : (*item)->name());
    }

    std::vector<v3d::brep::weight::Part> parts;
    for (std::size_t each = 0; each < pieces.size(); each++) {
        const Piece& piece = pieces[each];
        v3d::brep::weight::Part part{ .mesh = piece.geometry, .placed = piece.placed, .points = piece.weighing.points };
        for (const std::int64_t joint : joints) {
            const std::vector<Shares::Follower>& followers = shares[each].followers();
            const auto follower = std::ranges::find(followers, joint, &Shares::Follower::joint);
            part.groups.push_back(follower == followers.end() ? std::nullopt : std::optional(follower->groups.front()));
        }
        for (const std::string& group : piece.weighing.locked) {
            part.locked.push_back(*v3d::brep::weight::groupNamed(*piece.geometry, group));
        }
        parts.push_back(std::move(part));
    }
    const std::expected<std::vector<v3d::brep::weight::Weighed>, v3d::type::Failure> done = v3d::brep::weight::automatic(parts, segments, spread);
    if (!done) {
        return std::unexpected(done.error());
    }
    std::vector<Weighed> results;
    for (std::size_t each = 0; each < pieces.size(); each++) {
        const v3d::brep::weight::Weighed& weighed = (*done)[each];
        share(pieces[each], shares[each], held[each], weighed.unweighed);
        Weighed result{ .weighed = pieces[each].weighing.points.size() - weighed.unweighed.size(), .unreached = weighed.unweighed };
        for (const Index group : weighed.outside) {
            const auto joint = std::ranges::find(parts[each].groups, std::optional(group));
            result.outside.push_back(names[static_cast<std::size_t>(joint - parts[each].groups.begin())]);
        }
        results.push_back(std::move(result));
    }
    return results;
}

/**
 **/
std::expected<Weighed, v3d::type::Failure> weighByJoints(v3d::brep::BRep* geometry, const scene::Scene& scene, const Skinning& skinning,
    const Weighing& weighing) {
    return weighByJoints({ { .geometry = geometry, .skinning = skinning, .weighing = weighing } }, scene, weighing.spread)
        .transform([](const std::vector<Weighed>& weighed) { return weighed.front(); });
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
