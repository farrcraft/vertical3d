/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::skin {

/**
 **/
std::expected<const scene::deform::Deformer*, v3d::type::Failure> skinNamed(const scene::item::Mesh& mesh, const std::string& deformer) {
    const scene::deform::Stack& stack = mesh.deformers();
    if (deformer.empty()) {
        const auto skins = [](const scene::deform::Deformer& each) { return each.kind->binds(); };
        const auto count = std::ranges::count_if(stack.deformers(), skins);
        if (count != 1) {
            return v3d::type::fail(mesh.name() + (count == 0 ? " has no skin" : " has several skins, so name one"));
        }
        return &*std::ranges::find_if(stack.deformers(), skins);
    }
    const scene::deform::Deformer* const named = stack.named(deformer);
    if (named == nullptr) {
        return v3d::type::fail(mesh.name() + " has no deformer called " + deformer);
    }
    if (!named->kind->binds()) {
        return v3d::type::fail(deformer + " is not a skin");
    }
    return named;
}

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
