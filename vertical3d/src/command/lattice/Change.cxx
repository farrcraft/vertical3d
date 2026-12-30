/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>
#include <api/type/geometry/AABBox.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/skin/Held.h>
#include <vertical3d/src/command/Together.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Lattice.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

#include "Bend.h"
#include "Reshape.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::lattice {

namespace {

constexpr const char* TITLE = "Lattice";

/**
 * Extend a box round every point of a geometry.
 * @param matrix takes a point into the box's space
 **/
void extend(v3d::type::geometry::AABBox* box, const v3d::brep::BRep& geometry, const glm::mat4& matrix) {
    for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
        box->extend(glm::vec3(matrix * glm::vec4(geometry.vertex(vertex)->point(), 1.0F)));
    }
}

/**
 * The size of a box, with a tenth of the greatest along an axis that has none.
 **/
glm::vec3 sizeOf(const v3d::type::geometry::AABBox& box) {
    constexpr float THIN = 0.1F;
    glm::vec3 size = box.max() - box.min();
    const float greatest = std::max({ size.x, size.y, size.z });
    for (int axis = 0; axis < 3; axis++) {
        if (size[axis] <= 0.0F) {
            size[axis] = greatest > 0.0F ? greatest * THIN : 1.0F;
        }
    }
    return size;
}

/**
 * Add a deformer that bends a mesh by a lattice, and give it the document's next id.
 *
 * @param lattice the lattice's document id
 **/
skin::Held bent(scene::Scene* scene, const boost::shared_ptr<scene::item::Mesh>& mesh, std::int64_t lattice) {
    skin::Held held{ .mesh = mesh, .before = mesh->deformers(), .after = mesh->deformers() };
    std::unordered_set<std::string> taken;
    for (const scene::deform::Deformer& each : held.before.deformers()) {
        taken.insert(each.name);
    }
    const std::int64_t id = scene->nextDocumentId();
    scene->nextDocumentId(id + 1);
    held.after.add({ .id = id, .name = scene::Scene::unused(TITLE, taken), .kind = scene->kinds().named(scene::deform::Lattice::NAME), .item = lattice });
    return held;
}

};  // namespace

/**
 **/
Made fit(const boost::shared_ptr<scene::Scene>& scene, const scene::Meshes& meshes, const scene::item::lattice::Cage& cage) {
    if (meshes.empty()) {
        return v3d::type::fail("fit lattice: a mesh is given or selected");
    }
    const scene::evaluation::Evaluation shown = scene->evaluate();
    const bool alone = meshes.size() == 1;
    v3d::type::geometry::AABBox box;
    // an empty box is inside out, so that the first point sets both its corners
    box.extents(glm::vec3(std::numeric_limits<float>::max()), glm::vec3(std::numeric_limits<float>::lowest()));
    for (const boost::shared_ptr<scene::item::Mesh>& mesh : meshes) {
        extend(&box, *shown.shape(*mesh).geometry, alone ? glm::mat4(1.0F) : shown.placed(mesh->id()).world);
    }
    if (box.min().x > box.max().x) {
        return v3d::type::fail("fit lattice: " + (alone ? meshes.front()->name() + " has" : std::string("the meshes given have")) + " no points");
    }

    const boost::shared_ptr<scene::item::lattice::Lattice> lattice = boost::make_shared<scene::item::lattice::Lattice>();
    lattice->name(TITLE);
    lattice->cage(cage);
    const glm::vec3 middle = (box.min() + box.max()) * 0.5F;
    const v3d::type::Transform stands = alone ? shown.pose(*meshes.front()).stands() : v3d::type::Transform();
    lattice->placement({ .position = glm::vec3(stands.matrix() * glm::vec4(middle, 1.0F)), .rotation = stands.rotation, .scale = stands.scale * sizeOf(box) });
    lattice->documentId(scene->nextDocumentId());
    scene->nextDocumentId(lattice->documentId() + 1);

    std::vector<skin::Held> held;
    for (const boost::shared_ptr<scene::item::Mesh>& mesh : meshes) {
        held.push_back(bent(scene.get(), mesh, lattice->documentId()));
    }
    const std::string name = "fit lattice";
    const boost::shared_ptr<scene::item::Item> parent = alone ? scene->parent(meshes.front()->id()) : nullptr;
    return Change{ .command = boost::make_shared<Together>(name, std::vector<boost::shared_ptr<Command>>{
        boost::make_shared<Create>(scene, lattice, "lattice", parent), boost::make_shared<Bend>(scene, held, name) }),
        .said = "put a lattice round " + (alone ? meshes.front()->name() : std::to_string(meshes.size()) + " meshes") };
}

/**
 **/
Made use(const Change::Subject& subject, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice) {
    const std::string name = "use lattice";
    const std::string& item = subject.mesh->name();
    const scene::deform::Stack& stack = subject.mesh->deformers();
    const std::int64_t document = lattice->documentId();
    if (subject.deformer.empty()) {
        const auto already = std::ranges::find(stack.deformers(), document, &scene::deform::Deformer::item);
        if (already != stack.deformers().end()) {
            return Change{ .said = name + ": " + already->name + " of " + item + " bends by " + lattice->name() + " already" };
        }
        const std::vector<skin::Held> held{ bent(subject.scene.get(), subject.mesh, document) };
        return Change{ .command = boost::make_shared<Bend>(subject.scene, held, name), .said = item + " bends by " + lattice->name() };
    }
    const scene::deform::Deformer* const named = stack.named(subject.deformer);
    if (named == nullptr) {
        return v3d::type::fail(name + ": " + item + " has no deformer called " + subject.deformer);
    }
    if (named->kind->refers() != scene::item::Item::Kind::Lattice) {
        return v3d::type::fail(name + ": " + subject.deformer + " does not bend by a lattice");
    }
    if (named->item == document) {
        return Change{ .said = name + ": " + subject.deformer + " bends by " + lattice->name() + " already" };
    }
    skin::Held held{ .mesh = subject.mesh, .before = stack, .after = stack };
    held.after.refer(named->id, document);
    return Change{ .command = boost::make_shared<Bend>(subject.scene, std::vector<skin::Held>{ held }, name),
        .said = subject.deformer + " of " + item + " bends by " + lattice->name() };
}

/**
 **/
Made resize(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice,
    const scene::item::lattice::Counts& counts) {
    const std::string name = "resize lattice";
    if (!scene::item::lattice::Cage::valid(counts)) {
        return v3d::type::fail(name + ": a lattice has from " + std::to_string(scene::item::lattice::Cage::LEAST) + " to " +
            std::to_string(scene::item::lattice::Cage::MOST) + " points along each axis");
    }
    const std::string said = std::to_string(counts[0]) + " by " + std::to_string(counts[1]) + " by " + std::to_string(counts[2]) + " points";
    if (lattice->cage().counts() == counts) {
        return Change{ .said = name + ": " + lattice->name() + " has " + said + " already" };
    }
    const scene::Curves curves = scene->curves(lattice->id());
    const bool keyed = std::ranges::any_of(curves, [](const auto& driven) { return scene::item::lattice::Cage::partAt(driven.first).has_value(); });
    if (keyed) {
        return v3d::type::fail(name + ": the points of " + lattice->name() + " have keys, which other counts would give to other points");
    }
    return Change{ .command = boost::make_shared<Reshape>(scene, lattice, lattice->cage().resized(counts), name), .said = "gave " + lattice->name() + " " + said };
}

/**
 **/
Made interpolate(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::lattice::Lattice>& lattice,
    scene::item::lattice::Interpolation interpolation) {
    const std::string name = "interpolate lattice";
    const std::string named(scene::item::lattice::name(interpolation));
    if (lattice->cage().interpolation() == interpolation) {
        return Change{ .said = name + ": " + lattice->name() + " is " + named + " already" };
    }
    scene::item::lattice::Cage after = lattice->cage();
    after.interpolation(interpolation);
    return Change{ .command = boost::make_shared<Reshape>(scene, lattice, after, name), .said = "made " + lattice->name() + " " + named };
}

};  // namespace v3d::editor::command::lattice
