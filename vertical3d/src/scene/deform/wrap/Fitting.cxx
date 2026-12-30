/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fitting.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <expected>
#include <set>
#include <string>
#include <vector>

#include "Binding.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::deform::wrap {

namespace {

/**
 * The mesh item a deformer is bound to, or null for one that is not bound or whose mesh the scene
 * does not have.
 **/
boost::shared_ptr<item::Mesh> surfaceOf(const Scene& scene, const Deformer& deformer) {
    if (!deformer.binding || deformer.item == 0) {
        return nullptr;
    }
    const auto found = std::ranges::find(scene.items(), deformer.item, [](const boost::shared_ptr<item::Item>& each) { return each->documentId(); });
    return found == scene.items().end() ? nullptr : item::as<item::Mesh>(*found);
}

};  // namespace

/**
 **/
std::expected<void, v3d::type::Failure> fitting(const Scene& scene, const item::Mesh& mesh, const Deformer& deformer) {
    const boost::shared_ptr<item::Mesh> surface = surfaceOf(scene, deformer);
    return surface ? fits(*deformer.binding, *mesh.geometry(), *surface->geometry()) : std::expected<void, v3d::type::Failure>();
}

/**
 **/
std::vector<std::string> unfitted(const Scene& scene, const std::set<const v3d::brep::BRep*>& geometries) {
    std::vector<std::string> names;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        const boost::shared_ptr<item::Mesh> mesh = item::as<item::Mesh>(each);
        if (!mesh) {
            continue;
        }
        for (const Deformer& deformer : mesh->deformers().deformers()) {
            const boost::shared_ptr<item::Mesh> surface = surfaceOf(scene, deformer);
            const bool among = surface && (geometries.contains(mesh->geometry().get()) || geometries.contains(surface->geometry().get()));
            if (among && !fits(*deformer.binding, *mesh->geometry(), *surface->geometry())) {
                names.push_back(deformer.name + " of " + mesh->name());
            }
        }
    }
    return names;
}

};  // namespace v3d::editor::scene::deform::wrap
