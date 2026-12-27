/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <stdexcept>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::skin {

/**
 **/
std::vector<Held> edited(const scene::Meshes& meshes, const Edit& edit) {
    std::vector<Held> changed;
    for (const boost::shared_ptr<scene::item::Mesh>& mesh : meshes) {
        Held held{ .mesh = mesh, .before = mesh->deformers(), .after = mesh->deformers() };
        for (const scene::deform::Deformer& deformer : held.before.deformers()) {
            if (deformer.kind->binds()) {
                scene::deform::Skinning skinning = deformer.skinning;
                edit(&skinning);
                held.after.follow(deformer.id, skinning);
            }
        }
        if (held.after != held.before) {
            changed.push_back(held);
        }
    }
    return changed;
}

/**
 **/
void give(scene::Scene* scene, const scene::item::Mesh& mesh, const scene::deform::Stack& deformers) {
    if (!scene->deformers(mesh.id(), deformers)) {
        throw std::logic_error("a mesh's own deformers are refused");
    }
}

};  // namespace v3d::editor::command::skin
