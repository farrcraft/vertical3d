/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Looks.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Slots.h>
#include <api/material/Material.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/figure/Look.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include "Layers.h"

namespace v3d::editor::render {

Looks Looks::of(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation) {
    Looks made;
    std::set<std::string> names;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (!mesh || !scene.shown(mesh->id()).renders) {
            continue;
        }
        const scene::evaluation::Shape shown = evaluation.shape(*mesh);
        const v3d::brep::BRep& geometry = *shown.geometry;
        std::vector<std::string> worn(geometry.slots().size());
        std::set<std::string> layers;
        if (!mesh->materials().empty()) {
            std::set<v3d::brep::Index> used;
            for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
                if (const std::optional<v3d::brep::Index> slot = v3d::brep::slotOf(geometry, face)) {
                    used.insert(*slot);
                }
            }
            for (const v3d::brep::Index slot : used) {
                const boost::shared_ptr<const v3d::material::Material> material = scene.material(mesh->material(geometry.slots()[slot]));
                if (material) {
                    worn[slot] = material->name;
                    names.insert(material->name);
                    layers.merge(layersRead(*material));
                }
            }
        }
        const bool dressed = std::ranges::any_of(worn, [](const std::string& name) { return !name.empty(); });
        if (dressed) {
            made.worn_.emplace(mesh.get(), worn);
        }
        const Shape shape = made.shape(*mesh, shown);
        made.counts_[shape]++;
        made.layers_[shape].merge(layers);
    }
    std::ranges::copy_if(scene.materials(), std::back_inserter(made.materials_),
        [&names](const boost::shared_ptr<const v3d::material::Material>& material) { return names.contains(material->name); });
    return made;
}

void Looks::add(const scene::figure::Surfaces::Made& figures) {
    std::set<std::string> held;
    for (const boost::shared_ptr<const v3d::material::Material>& material : materials_) {
        held.insert(material->name);
    }
    for (const boost::shared_ptr<const scene::figure::Surface>& surface : figures) {
        const boost::shared_ptr<const scene::figure::Look>& look = surface->look;
        if (!held.insert(look->material.name).second) {
            continue;
        }
        materials_.push_back(boost::shared_ptr<const v3d::material::Material>(look, &look->material));
        if (look->blended) {
            blended_.insert(look->material.name);
        }
    }
}

bool Looks::blended(const std::string& material) const {
    return blended_.contains(material);
}

const scene::Materials& Looks::materials() const noexcept {
    return materials_;
}

Looks::Shape Looks::shape(const scene::item::Mesh& item, const scene::evaluation::Shape& shown) const {
    return { .geometry = shown.geometry.get(), .dressed = worn_.contains(&item) };
}

std::vector<std::string> Looks::worn(const scene::item::Mesh& item) const {
    const auto found = worn_.find(&item);
    return found == worn_.end() ? std::vector<std::string>{ std::string() } : found->second;
}

bool Looks::shared(const Shape& shape) const {
    const auto found = counts_.find(shape);
    return found != counts_.end() && found->second > 1U;
}

std::set<std::string> Looks::layers(const Shape& shape) const {
    const auto found = layers_.find(shape);
    return found == layers_.end() ? std::set<std::string>() : found->second;
}

};  // namespace v3d::editor::render
