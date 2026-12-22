/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "TextureSet.h"

#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/material/textures/Set.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <expected>
#include <string>
#include <vector>

#include "Look.h"
#include "Material.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
TextureSet::Made TextureSet::read(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::textures::Set& set, const Target& target) {
    const Material::Held held = target.material.nil() ? nullptr : scene->material(target.material);
    if (!held && !target.material.nil()) {
        return v3d::type::fail("the scene has no such material");
    }
    const boost::shared_ptr<v3d::material::Material> changed = held
        ? boost::make_shared<v3d::material::Material>(*held)
        : boost::make_shared<v3d::material::Material>(v3d::material::Material::make(scene->available(set.name, v3d::material::Id())));
    const std::vector<std::string> faults = v3d::material::check(*changed);
    if (const std::expected<void, v3d::type::Failure> applied = v3d::material::textures::apply(set, changed.get()); !applied) {
        return std::unexpected(applied.error());
    }
    for (const std::string& fault : v3d::material::check(*changed)) {
        if (std::ranges::find(faults, fault) == faults.end()) {
            return v3d::type::fail(fault);
        }
    }
    const boost::shared_ptr<Material> material =
        boost::make_shared<Material>(scene, Material::Change{ .before = held, .after = changed }, "read texture set");
    if (target.wearers.empty()) {
        return boost::make_shared<TextureSet>(material, nullptr);
    }
    // an assignment names a material the scene holds, so the scene has it while one is worked out
    material->redo();
    const Look::Made look = Look::assign(scene, target.wearers, changed->id);
    material->undo();
    if (!look) {
        return std::unexpected(look.error());
    }
    return boost::make_shared<TextureSet>(material, *look);
}

/**
 **/
TextureSet::TextureSet(const boost::shared_ptr<Material>& material, const boost::shared_ptr<Look>& look) :
    material_(material),
    look_(look) {
}

/**
 **/
void TextureSet::undo() {
    if (look_) {
        look_->undo();
    }
    material_->undo();
}

/**
 **/
void TextureSet::redo() {
    material_->redo();
    if (look_) {
        look_->redo();
    }
}

/**
 **/
std::string TextureSet::name() const {
    return material_->name();
}

/**
 **/
bool TextureSet::empty() const {
    return material_->empty() && (!look_ || look_->empty());
}

/**
 **/
v3d::material::Id TextureSet::material() const noexcept {
    return material_->id();
}

};  // namespace v3d::editor::command
