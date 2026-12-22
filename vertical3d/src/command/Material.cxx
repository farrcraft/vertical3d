/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Material.h"

#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

namespace {

/**
 * Why a change to a material the scene does not hold is refused.
 **/
const char* const MISSING = "the scene has no such material";

/**
 * The inputs an address is among, or null when the material has no such shader or node.
 **/
std::map<std::string, v3d::material::Input>* inputsOf(v3d::material::Material* material, const Material::Address& address) {
    std::optional<v3d::material::Shader>* shader = nullptr;
    switch (address.owner) {
        case Material::Address::Owner::Surface:
            shader = &material->surface;
            break;
        case Material::Address::Owner::Displacement:
            shader = &material->displacement;
            break;
        case Material::Address::Owner::Volume:
            shader = &material->volume;
            break;
        case Material::Address::Owner::Node: {
            const auto found = material->nodes.find(address.node);
            return found == material->nodes.end() ? nullptr : &found->second.inputs;
        }
    }
    return shader->has_value() ? &(*shader)->inputs : nullptr;
}

/**
 * What an address is on, for a refusal.
 **/
std::string ownerOf(const Material::Address& address) {
    switch (address.owner) {
        case Material::Address::Owner::Surface: return "surface";
        case Material::Address::Owner::Displacement: return "displacement";
        case Material::Address::Owner::Volume: return "volume";
        case Material::Address::Owner::Node: return "node " + address.node;
    }
    return std::string();
}

};  // namespace

/**
 **/
Material::Material(const boost::shared_ptr<scene::Scene>& scene, const Change& change, const std::string& what) :
    scene_(scene),
    change_(change),
    what_(what) {
}

/**
 **/
boost::shared_ptr<Material> Material::create(const boost::shared_ptr<scene::Scene>& scene, const std::string& name) {
    const Held made = boost::make_shared<const v3d::material::Material>(
        v3d::material::Material::make(scene->available(name, v3d::material::Id())));
    return boost::make_shared<Material>(scene, Change{ .after = made }, "create material");
}

/**
 **/
Material::Made Material::duplicate(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id) {
    const Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    const boost::shared_ptr<v3d::material::Material> copy = boost::make_shared<v3d::material::Material>(*held);
    copy->id = v3d::material::Id::make();
    copy->name = scene->available(held->name, copy->id);
    return boost::make_shared<Material>(scene, Change{ .after = copy }, "duplicate material");
}

/**
 **/
Material::Made Material::rename(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const std::string& name) {
    const Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    const boost::shared_ptr<v3d::material::Material> renamed = boost::make_shared<v3d::material::Material>(*held);
    renamed->name = scene->available(name, id);
    return boost::make_shared<Material>(scene, Change{ .before = held, .after = renamed }, "rename material");
}

/**
 **/
Material::Made Material::remove(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id) {
    const Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    return boost::make_shared<Material>(scene, Change{ .before = held }, "delete material");
}

/**
 **/
Material::Made Material::set(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& id, const Address& address,
    const std::optional<v3d::material::Input>& input) {
    const Held held = scene->material(id);
    if (!held) {
        return v3d::type::fail(MISSING);
    }
    const boost::shared_ptr<v3d::material::Material> changed = boost::make_shared<v3d::material::Material>(*held);
    std::map<std::string, v3d::material::Input>* inputs = inputsOf(changed.get(), address);
    if (inputs == nullptr) {
        return v3d::type::fail("material " + held->name + " has no " + ownerOf(address));
    }
    if (address.input.empty()) {
        return v3d::type::fail("an input is set by its name, and none was given");
    }
    if (input) {
        inputs->insert_or_assign(address.input, *input);
    } else {
        inputs->erase(address.input);
    }
    const std::vector<std::string> faults = v3d::material::check(*held);
    for (const std::string& fault : v3d::material::check(*changed)) {
        if (std::ranges::find(faults, fault) == faults.end()) {
            return v3d::type::fail(fault);
        }
    }
    return boost::make_shared<Material>(scene, Change{ .before = held, .after = changed }, (input ? "set " : "clear ") + address.input);
}

/**
 **/
void Material::apply(const Change& change) {
    if (!change.after) {
        if (change.before) {
            worn_ = scene_->wearing(change.before->id);
            scene_->remove(change.before->id);
        }
    } else if (change.before) {
        scene_->replace(*change.after);
    } else {
        scene_->add(*change.after);
        for (const scene::Scene::Worn& each : worn_) {
            scene::item::Mesh::Mapping given = each.mesh->materials();
            given[each.slot] = change.after->id;
            each.mesh->materials(given);
        }
        worn_.clear();
    }
}

/**
 **/
void Material::undo() {
    apply({ .before = change_.after, .after = change_.before });
}

/**
 **/
void Material::redo() {
    apply(change_);
}

/**
 **/
std::string Material::name() const {
    return what_;
}

/**
 **/
bool Material::empty() const {
    const auto& [before, after] = change_;
    return before == after || (before && after && *before == *after);
}

/**
 **/
v3d::material::Id Material::id() const noexcept {
    if (change_.after) {
        return change_.after->id;
    }
    return change_.before ? change_.before->id : v3d::material::Id();
}

};  // namespace v3d::editor::command
