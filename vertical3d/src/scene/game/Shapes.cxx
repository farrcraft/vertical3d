/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shapes.h"

#include <api/animation/Pose.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/model/Model.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Beneath.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/exchange/Skinned.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "Difference.h"
#include "Source.h"
#include "Translation.h"

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::game {

namespace {

/**
 * Move points as an engine's vertex shader does.
 * @param back the matrix from the world to the space the points are wanted in
 **/
void bend(const std::vector<v3d::model::Model::Influence>& influences, const std::vector<glm::mat4>& palette, const glm::dmat4& back,
    std::vector<glm::vec3>* points) {
    for (std::size_t point = 0; point < points->size(); point++) {
        const v3d::model::Model::Influence& influence = influences[point];
        glm::dvec4 sum(0.0);
        for (glm::length_t each = 0; each < glm::vec4::length(); each++) {
            if (influence.weights[each] > 0.0F) {
                sum += glm::dmat4(palette[influence.joints[each]]) * glm::dvec4((*points)[point], 1.0F) * static_cast<double>(influence.weights[each]);
            }
        }
        (*points)[point] = glm::vec3(back * sum);
    }
}

};  // namespace

/**
 **/
const evaluation::Evaluation& Shapes::of(const Scene& scene) {
    const Scene::Revision now = scene.revision();
    if (revision_ == now) {
        return evaluation_;
    }
    revision_ = now;
    difference_ = {};
    bound_.clear();
    std::erase_if(kept_, [&scene](const auto& each) { return !scene.mesh(each.first); });
    const evaluation::Evaluation shown = scene.evaluate();
    evaluation_ = shown;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        const boost::shared_ptr<item::Mesh> mesh = item::as<item::Mesh>(each);
        if (!mesh || mesh->deformers().empty() || !scene.shown(mesh->id()).views) {
            continue;
        }
        const deform::Stack stack = exchange::working(scene, *mesh);
        if (const std::optional<exchange::Skinned> skinned = exchange::skinnedBy(scene, *mesh, stack)) {
            take(scene, shown, *mesh, stack, *skinned);
        }
    }
    return evaluation_;
}

/**
 **/
void Shapes::take(const Scene& scene, const evaluation::Evaluation& shown, const item::Mesh& mesh, const deform::Stack& stack,
    const exchange::Skinned& skinned) {
    const glm::mat4 world = shown.placed(mesh.id()).world;
    const glm::dmat4 back = glm::inverse(glm::dmat4(world));
    if (!deform::finite(back)) {
        return;
    }
    const Source source = Source::of(scene, mesh, skinned);
    auto found = kept_.find(mesh.id());
    if (found == kept_.end() || found->second.source != source) {
        made_++;
        Kept fresh{ .source = source, .translation = Translation::of(source) };
        if (found != kept_.end()) {
            fresh.geometry = found->second.geometry;
            fresh.changes = found->second.changes;
            fresh.points = std::move(found->second.points);
            fresh.shape = found->second.shape;
        }
        found = kept_.insert_or_assign(mesh.id(), std::move(fresh)).first;
    }
    Kept& kept = found->second;
    if (!kept.translation) {
        return;
    }

    std::vector<glm::mat4> palette;
    v3d::animation::palette(kept.translation->skeleton, kept.translation->pose(scene, shown), &palette);
    std::vector<glm::vec3> points = evaluation::beneath(scene, shown, mesh, stack, skinned.place);
    bend(kept.translation->influences(skinned.influences), palette, back, &points);

    if (kept.geometry != mesh.geometry() || kept.changes != mesh.geometry()->changes() || kept.points != points) {
        kept.geometry = mesh.geometry();
        kept.changes = mesh.geometry()->changes();
        kept.points = std::move(points);
        kept.shape = { .geometry = deform::moved(*mesh.geometry(), kept.points),
            .source = { .geometry = mesh.geometry(), .item = mesh.id(), .game = true }, .revision = ++shapes_ };
    }
    evaluation_.shape(mesh.id(), kept.shape);

    difference_.skins++;
    compare(mesh, *shown.shape(mesh).geometry, kept.points, world);
    std::map<std::int64_t, glm::mat4> own;
    for (const exchange::Skinned::Joint& joint : skinned.joints) {
        own.try_emplace(joint.item, joint.matrix);
    }
    bool apart = false;
    for (const auto& [joint, matrix] : own) {
        apart = bound_.try_emplace(joint, matrix).first->second != matrix || apart;
    }
    difference_.apart += apart ? 1 : 0;
}

/**
 **/
void Shapes::compare(const item::Mesh& mesh, const v3d::brep::BRep& editor, const std::vector<glm::vec3>& points, const glm::mat4& world) {
    constexpr float ROUNDED = 1e-5F;    // of how far the points are from the origin, in the world
    float furthest = 0.0F;
    float reach = 0.0F;
    for (std::size_t each = 0; each < points.size(); each++) {
        const glm::vec3 place = editor.vertex(static_cast<v3d::brep::Index>(each))->point();
        furthest = std::max(furthest, glm::length(glm::mat3(world) * (points[each] - place)));
        reach = std::max(reach, glm::length(glm::vec3(world * glm::vec4(place, 1.0F))));
    }
    if (furthest > reach * ROUNDED && furthest > difference_.furthest) {
        difference_.furthest = furthest;
        difference_.mesh = mesh.name();
    }
}

/**
 **/
const Difference& Shapes::difference() const noexcept {
    return difference_;
}

/**
 **/
std::size_t Shapes::made() const noexcept {
    return made_;
}

};  // namespace v3d::editor::scene::game
