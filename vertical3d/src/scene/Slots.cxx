/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slots.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::editor::scene {

/**
 **/
item::flat::Setup slotsOf(const item::flat::Setup& setup, const std::function<bool(const item::flat::Slot& slot)>& taken) {
    item::flat::Setup found = setup;
    std::erase_if(found.slots, [&taken](const item::flat::Slot& slot) { return !taken(slot); });
    std::erase_if(found.attachments, [&found](const item::flat::Attachment& each) { return found.slot(each.slot) == nullptr; });
    for (item::flat::Skin& skin : found.skins) {
        std::erase_if(skin.attachments, [&found](std::int64_t id) { return found.attachment(id) == nullptr; });
    }
    return found;
}

/**
 **/
item::flat::Setup renumbered(const item::flat::Setup& setup, const std::map<std::int64_t, std::int64_t>& joints, std::int64_t* next) {
    item::flat::Setup made = setup;
    std::map<std::int64_t, std::int64_t> ids;
    const auto by = [](const std::map<std::int64_t, std::int64_t>& numbers, std::int64_t id) {
        const auto found = numbers.find(id);
        return found == numbers.end() ? id : found->second;
    };
    for (item::flat::Slot& slot : made.slots) {
        ids[slot.id] = *next;
        slot.id = (*next)++;
        slot.joint = by(joints, slot.joint);
    }
    for (item::flat::Attachment& attachment : made.attachments) {
        ids[attachment.id] = *next;
        attachment.id = (*next)++;
        attachment.slot = ids.at(attachment.slot);
    }
    for (item::flat::Attachment& attachment : made.attachments) {
        if (auto* const mesh = std::get_if<item::flat::Mesh>(&attachment.shape)) {
            mesh->geometry = boost::make_shared<v3d::brep::BRep>(*mesh->geometry);
            for (item::flat::Mesh::Bind& bind : mesh->binds) {
                bind.joint = by(joints, bind.joint);
            }
        } else if (auto* const linked = std::get_if<item::flat::LinkedMesh>(&attachment.shape)) {
            linked->source = by(ids, linked->source);
        }
    }
    for (item::flat::Skin& skin : made.skins) {
        for (std::int64_t& held : skin.attachments) {
            held = ids.at(held);
        }
    }
    return made;
}

/**
 **/
std::string parted(const item::flat::Setup& setup, const std::set<std::int64_t>& moving) {
    const auto goes = [&setup, &moving](const item::flat::Attachment& attachment) { return moving.contains(setup.slot(attachment.slot)->joint); };
    for (const item::flat::Attachment& attachment : setup.attachments) {
        const std::string named = "the mesh " + attachment.name + " of the slot " + setup.slot(attachment.slot)->name;
        const bool going = goes(attachment);
        const auto* const mesh = std::get_if<item::flat::Mesh>(&attachment.shape);
        const auto apart = [&moving, going](const item::flat::Mesh::Bind& bind) { return moving.contains(bind.joint) != going; };
        if (mesh != nullptr && std::ranges::any_of(mesh->binds, apart)) {
            return named + " is bound to joints that would be in two figures";
        }
        const auto* const linked = std::get_if<item::flat::LinkedMesh>(&attachment.shape);
        if (linked != nullptr && goes(*setup.attachment(linked->source)) != going) {
            return named + " is linked to one that would be in another figure";
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> join(item::flat::Setup* into, const item::flat::Setup& slots, std::size_t place) {
    item::flat::Setup joined = *into;
    for (const item::flat::Skin& skin : slots.skins) {
        auto found = std::ranges::find(joined.skins, skin.id, &item::flat::Skin::id);
        if (found == joined.skins.end() && &skin == &slots.skins.front()) {
            found = joined.skins.begin();
        }
        if (found != joined.skins.end()) {
            found->attachments.insert(found->attachments.end(), skin.attachments.begin(), skin.attachments.end());
        } else if (!skin.attachments.empty()) {
            return v3d::type::fail("the skin '" + skin.name + "' holds what its slots show");
        }
    }
    std::unordered_set<std::string> names;
    for (const item::flat::Slot& slot : joined.slots) {
        names.insert(slot.name);
    }
    auto at = joined.slots.begin() + static_cast<std::ptrdiff_t>(std::min(place, joined.slots.size()));
    for (item::flat::Slot slot : slots.slots) {
        slot.name = Scene::unused(slot.name, names);
        names.insert(slot.name);
        at = joined.slots.insert(at, slot) + 1;
    }
    joined.attachments.insert(joined.attachments.end(), slots.attachments.begin(), slots.attachments.end());
    *into = joined;
    return {};
}

/**
 **/
item::flat::Attachment* attachmentNamed(item::flat::Setup* setup, std::int64_t slot, const std::string& name) {
    const auto wanted = [slot, &name](const item::flat::Attachment& each) { return each.slot == slot && each.name == name; };
    for (const item::flat::Skin& skin : setup->skins) {
        for (const std::int64_t id : skin.attachments) {
            const auto held = std::ranges::find(setup->attachments, id, &item::flat::Attachment::id);
            if (held != setup->attachments.end() && wanted(*held)) {
                return &*held;
            }
        }
    }
    const auto loose = std::ranges::find_if(setup->attachments, wanted);
    return loose == setup->attachments.end() ? nullptr : &*loose;
}

/**
 **/
bool gives(const item::flat::Setup& setup, std::int64_t slot, const std::string& name) {
    return std::ranges::any_of(setup.skins, [&](const item::flat::Skin& skin) {
        return std::ranges::any_of(skin.attachments, [&](std::int64_t id) {
            const item::flat::Attachment* const each = setup.attachment(id);
            return each != nullptr && each->slot == slot && each->name == name;
        });
    });
}

};  // namespace v3d::editor::scene
