/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Look.h"

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Slots.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Attribute.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Look::Draft::Draft(const boost::shared_ptr<scene::Scene>& scene) : scene_(scene) {
}

/**
 **/
v3d::brep::BRep& Look::Draft::geometry(const scene::item::Mesh& item) {
    const boost::shared_ptr<v3d::brep::BRep>& mesh = item.geometry();
    Copied& held = geometries_[mesh.get()];
    if (!held.copy) {
        held = { .mesh = mesh, .copy = boost::make_shared<v3d::brep::BRep>(*mesh) };
    }
    return *held.copy;
}

/**
 **/
scene::item::Mesh::Mapping& Look::Draft::materials(const boost::shared_ptr<scene::item::Mesh>& item) {
    Wearer& held = wearers_[item.get()];
    if (!held.item) {
        held = { .item = item, .before = item->materials(), .after = item->materials() };
    }
    return held.after;
}

/**
 **/
v3d::material::Id Look::Draft::worn(const boost::shared_ptr<scene::item::Mesh>& item, const std::optional<v3d::brep::Index>& slot) {
    if (!slot) {
        return v3d::material::Id();
    }
    const scene::item::Mesh::Mapping& held = materials(item);
    const auto found = held.find(geometry(*item).slots()[*slot]);
    return found == held.end() ? v3d::material::Id() : found->second;
}

/**
 **/
bool Look::Draft::keeps(const boost::shared_ptr<scene::item::Mesh>& item, const std::optional<v3d::brep::Index>& from,
    const std::optional<v3d::brep::Index>& to) {
    return std::ranges::all_of(scene_->sharing(item->geometry().get()),
        [&](const boost::shared_ptr<scene::item::Mesh>& other) { return other == item || worn(other, from) == worn(other, to); });
}

/**
 **/
void Look::Draft::give(const boost::shared_ptr<scene::item::Mesh>& item, v3d::brep::Index slot, const v3d::material::Id& material) {
    const std::string& name = geometry(*item).slots()[slot];
    if (material.nil()) {
        materials(item).erase(name);
    } else {
        materials(item)[name] = material;
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Look::Draft::separate(const boost::shared_ptr<scene::item::Mesh>& item,
    const std::vector<v3d::brep::Index>& faces, const std::optional<v3d::brep::Index>& from, const v3d::material::Id& material,
    const std::string& name) {
    v3d::brep::BRep& mesh = geometry(*item);
    const std::unordered_set<std::string> taken(mesh.slots().begin(), mesh.slots().end());
    const std::expected<v3d::brep::Index, v3d::type::Failure> added = v3d::brep::addSlot(mesh, scene::Scene::unused(name, taken));
    if (!added) {
        return std::unexpected(added.error());
    }
    if (const v3d::brep::Assigned moved = v3d::brep::setSlot(mesh, faces, *added); !moved) {
        return std::unexpected(moved.error());
    }
    for (const boost::shared_ptr<scene::item::Mesh>& other : scene_->sharing(item->geometry().get())) {
        give(other, *added, other == item ? material : worn(other, from));
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Look::Draft::dress(const boost::shared_ptr<scene::item::Mesh>& item, const v3d::material::Id& material,
    const std::string& name) {
    if (material.nil()) {
        materials(item).clear();
        return {};
    }
    const v3d::brep::BRep& mesh = geometry(*item);
    std::vector<v3d::brep::Index> bare;
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        if (!v3d::brep::slotOf(mesh, face)) {
            bare.push_back(face);
        }
    }
    if (!bare.empty() || mesh.slots().empty()) {
        if (auto made = separate(item, bare, std::nullopt, material, name); !made) {
            return made;
        }
    }
    for (v3d::brep::Index slot = 0; slot < mesh.slots().size(); slot++) {
        give(item, slot, material);
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Look::Draft::dress(const boost::shared_ptr<scene::item::Mesh>& item,
    const std::vector<v3d::brep::Index>& faces, const std::optional<v3d::brep::Index>& from, const v3d::material::Id& material,
    const std::string& name) {
    if (worn(item, from) == material) {
        return {};
    }
    v3d::brep::BRep& mesh = geometry(*item);
    const auto move = [&mesh, &faces](const std::optional<v3d::brep::Index>& to) {
        return v3d::brep::setSlot(mesh, faces, to).transform([](bool /*changed*/) {});
    };
    for (v3d::brep::Index slot = 0; slot < mesh.slots().size(); slot++) {
        if (worn(item, slot) == material && keeps(item, from, slot)) {
            return move(slot);
        }
    }
    if (from) {
        std::size_t held = 0;
        for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
            held += v3d::brep::slotOf(mesh, face) == from ? 1 : 0;
        }
        if (held == faces.size()) {
            give(item, *from, material);
            return {};
        }
    }
    if (material.nil() && keeps(item, from, std::nullopt)) {
        return move(std::nullopt);
    }
    return separate(item, faces, from, material, name);
}

/**
 **/
boost::shared_ptr<Look> Look::Draft::made(const std::string& what) const {
    std::vector<Geometry> geometries;
    for (const auto& [mesh, held] : geometries_) {
        if (mesh->slots() != held.copy->slots() || !(mesh->attributes() == held.copy->attributes())) {
            geometries.push_back({ .mesh = held.mesh, .before = { .names = mesh->slots(), .attributes = mesh->attributes() },
                .after = { .names = held.copy->slots(), .attributes = held.copy->attributes() } });
        }
    }
    std::vector<Wearer> wearers;
    for (const auto& [item, held] : wearers_) {
        if (held.before != held.after) {
            wearers.push_back(held);
        }
    }
    return boost::make_shared<Look>(geometries, wearers, what);
}

/**
 **/
std::expected<std::string, v3d::type::Failure> Look::nameFor(const scene::Scene& scene, const v3d::material::Id& material) {
    if (material.nil()) {
        return "Slot";
    }
    const boost::shared_ptr<const v3d::material::Material> held = scene.material(material);
    if (!held) {
        return v3d::type::fail("the scene has no such material");
    }
    return held->name;
}

/**
 **/
std::string Look::called(const v3d::material::Id& material) {
    return material.nil() ? "clear material" : "assign material";
}

/**
 **/
Look::Made Look::assign(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items, const v3d::material::Id& material) {
    const std::expected<std::string, v3d::type::Failure> name = nameFor(*scene, material);
    if (!name) {
        return std::unexpected(name.error());
    }
    Draft draft(scene);
    bool any = false;
    for (const boost::shared_ptr<scene::item::Item>& each : items) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(each);
        if (!mesh) {
            continue;
        }
        any = true;
        if (const auto dressed = draft.dress(mesh, material, *name); !dressed) {
            return std::unexpected(dressed.error());
        }
    }
    if (!any) {
        return v3d::type::fail("a material is assigned to meshes, and none was given");
    }
    return draft.made(called(material));
}

/**
 **/
Look::Made Look::assignFaces(const boost::shared_ptr<scene::Scene>& scene, const v3d::material::Id& material) {
    const std::expected<std::string, v3d::type::Failure> name = nameFor(*scene, material);
    if (!name) {
        return std::unexpected(name.error());
    }
    Draft draft(scene);
    bool any = false;
    // two items that share a geometry each dress their own selected faces
    for (const boost::shared_ptr<scene::item::Mesh>& item : scene->selected<scene::item::Mesh>()) {
        std::map<std::optional<v3d::brep::Index>, std::vector<v3d::brep::Index>> groups;
        for (const v3d::brep::Index face : attributeParts(*scene, *item, scene::item::Component::Face)) {
            groups[v3d::brep::slotOf(draft.geometry(*item), face)].push_back(face);
        }
        any = any || !groups.empty();
        for (const auto& [from, faces] : groups) {
            if (const auto dressed = draft.dress(item, faces, from, material, *name); !dressed) {
                return std::unexpected(dressed.error());
            }
        }
    }
    if (!any) {
        return v3d::type::fail("no face is selected");
    }
    return draft.made(called(material));
}

/**
 **/
std::expected<v3d::brep::Index, v3d::type::Failure> Look::placeOf(const boost::shared_ptr<scene::item::Mesh>& item, const std::string& slot) {
    if (!item) {
        return v3d::type::fail("a material slot is a mesh's, and none was given");
    }
    const std::vector<std::string>& slots = item->geometry()->slots();
    const auto found = std::ranges::find(slots, slot);
    if (found == slots.end()) {
        return v3d::type::fail(item->name() + " has no material slot " + slot);
    }
    return static_cast<v3d::brep::Index>(found - slots.begin());
}

/**
 **/
Look::Made Look::renameSlot(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Mesh>& item,
    const Renaming& renaming) {
    const std::expected<v3d::brep::Index, v3d::type::Failure> place = placeOf(item, renaming.slot);
    if (!place) {
        return std::unexpected(place.error());
    }
    Draft draft(scene);
    v3d::brep::BRep& mesh = draft.geometry(*item);
    std::unordered_set<std::string> taken(mesh.slots().begin(), mesh.slots().end());
    taken.erase(renaming.slot);
    const std::string unique = scene::Scene::unused(renaming.name, taken);
    if (const auto renamed = v3d::brep::renameSlot(mesh, *place, unique); !renamed) {
        return std::unexpected(renamed.error());
    }
    for (const boost::shared_ptr<scene::item::Mesh>& each : scene->sharing(item->geometry().get())) {
        if (auto held = draft.materials(each).extract(renaming.slot)) {
            held.key() = unique;
            draft.materials(each).insert(std::move(held));
        }
    }
    return draft.made("rename material slot");
}

/**
 **/
Look::Made Look::removeSlot(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<scene::item::Mesh>& item, const std::string& slot) {
    const std::expected<v3d::brep::Index, v3d::type::Failure> place = placeOf(item, slot);
    if (!place) {
        return std::unexpected(place.error());
    }
    Draft draft(scene);
    if (const auto removed = v3d::brep::removeSlot(draft.geometry(*item), *place); !removed) {
        return std::unexpected(removed.error());
    }
    for (const boost::shared_ptr<scene::item::Mesh>& each : scene->sharing(item->geometry().get())) {
        draft.materials(each).erase(slot);
    }
    return draft.made("remove material slot");
}

/**
 **/
Look::Look(const std::vector<Geometry>& geometries, const std::vector<Wearer>& wearers, const std::string& what) :
    geometries_(geometries),
    wearers_(wearers),
    what_(what) {
}

/**
 **/
void Look::put(v3d::brep::BRep* mesh, const Slots& slots) {
    mesh->slots() = slots.names;
    mesh->attributes() = slots.attributes;
    mesh->touch();
}

/**
 **/
void Look::undo() {
    for (const Geometry& each : geometries_) {
        put(each.mesh.get(), each.before);
    }
    for (const Wearer& each : wearers_) {
        each.item->materials(each.before);
    }
}

/**
 **/
void Look::redo() {
    for (const Geometry& each : geometries_) {
        put(each.mesh.get(), each.after);
    }
    for (const Wearer& each : wearers_) {
        each.item->materials(each.after);
    }
}

/**
 **/
std::string Look::name() const {
    return what_;
}

/**
 **/
bool Look::empty() const noexcept {
    return geometries_.empty() && wearers_.empty();
}

};  // namespace v3d::editor::command
