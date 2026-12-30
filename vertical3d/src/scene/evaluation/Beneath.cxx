/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Beneath.h"

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <list>
#include <optional>
#include <unordered_map>
#include <vector>

#include "Evaluation.h"
#include "Shape.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::evaluation {

/**
 **/
std::vector<glm::vec3> beneath(const Scene& scene, const Evaluation& shown, const item::Mesh& mesh, const deform::Stack& stack, std::size_t place) {
    std::vector<glm::vec3> points = deform::pointsOf(*mesh.geometry());
    if (place == 0) {
        return points;
    }
    deform::Stack posed = stack;
    for (const Pose::Setting& setting : shown.pose(mesh).deformers) {
        posed.set(setting.path, setting.value);
    }
    std::unordered_map<std::int64_t, boost::shared_ptr<item::Item>> documents;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        documents.emplace(each->documentId(), each);
    }
    for (std::size_t each = 0; each < place; each++) {
        const deform::Deformer& deformer = posed.deformers()[each];
        if (!deformer.on) {
            continue;
        }
        std::vector<deform::Kind::Found> found;
        std::list<glm::mat4> worlds;    // each stays where it is as others are added
        std::list<Shape> shapes;
        std::list<Pose> poses;
        for (const deform::Reference& reference : deformer.kind->references(deformer)) {
            deform::Kind::Found& one = found.emplace_back();
            const auto read = documents.find(reference.item == 0 ? mesh.documentId() : reference.item);
            if (read == documents.end()) {
                continue;
            }
            if (reference.result == deform::Reference::Result::World) {
                one.world = &worlds.emplace_back(shown.placed(read->second->id()).world);
            } else if (reference.result == deform::Reference::Result::Cage) {
                const std::optional<item::lattice::Cage>& cage = poses.emplace_back(shown.pose(*read->second)).cage;
                one.cage = cage ? &*cage : nullptr;
            } else if (const boost::shared_ptr<item::Mesh> other = item::as<item::Mesh>(read->second); other && other->id() != mesh.id()) {
                one.shape = shapes.emplace_back(shown.shape(*other)).geometry.get();
            }
        }
        deformer.kind->apply({ .geometry = *mesh.geometry(), .deformer = deformer, .found = found }, points);
    }
    return points;
}

};  // namespace v3d::editor::scene::evaluation
