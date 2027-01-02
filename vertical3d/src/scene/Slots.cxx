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
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

namespace {

/**
 * Weld a copied mesh to the copies of its sources.
 *
 * @param ids each copy's id, by its original's
 * @param rebound whether the copy is bound to other joints than its original
 **/
void weldTo(const std::map<std::int64_t, std::int64_t>& ids, bool rebound, item::flat::Mesh* mesh) {
    std::erase_if(mesh->welds, [&](const item::flat::Mesh::Weld& weld) { return rebound && !ids.contains(weld.source); });
    for (item::flat::Mesh::Weld& weld : mesh->welds) {
        const auto copy = ids.find(weld.source);
        weld.source = copy == ids.end() ? weld.source : copy->second;
    }
}

};  // namespace

/**
 **/
item::flat::Setup slotsOf(const item::flat::Setup& setup, const std::function<bool(const item::flat::Slot& slot)>& taken) {
    item::flat::Setup found = setup;
    std::erase_if(found.slots, [&taken](const item::flat::Slot& slot) { return !taken(slot); });
    std::erase_if(found.attachments, [&found](const item::flat::Attachment& each) { return found.slot(each.slot) == nullptr; });
    for (item::flat::Skin& skin : found.skins) {
        std::erase_if(skin.attachments, [&found](std::int64_t id) { return found.attachment(id) == nullptr; });
        skin.joints.clear();
    }
    return found;
}

/**
 **/
item::flat::Setup slotsOn(const item::flat::Setup& setup, const std::function<bool(std::int64_t joint)>& joints) {
    item::flat::Setup found = slotsOf(setup, [&joints](const item::flat::Slot& slot) { return joints(slot.joint); });
    for (item::flat::Skin& skin : found.skins) {
        std::ranges::copy_if(setup.skin(skin.id)->joints, std::back_inserter(skin.joints), joints);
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
        if (const boost::shared_ptr<v3d::brep::BRep> geometry = attachment.geometry()) {
            attachment.geometry(boost::make_shared<v3d::brep::BRep>(*geometry));
        }
        const std::set<std::int64_t> bound = attachment.joints();
        attachment.bindTo([&](std::int64_t joint) { return by(joints, joint); });
        if (auto* const mesh = std::get_if<item::flat::Mesh>(&attachment.shape)) {
            weldTo(ids, attachment.joints() != bound, mesh);
        } else if (auto* const linked = std::get_if<item::flat::LinkedMesh>(&attachment.shape)) {
            linked->source = by(ids, linked->source);
        } else if (auto* const clip = std::get_if<item::flat::outline::Clipping>(&attachment.shape)) {
            clip->end = by(ids, clip->end);
        }
    }
    for (item::flat::Skin& skin : made.skins) {
        for (std::int64_t& held : skin.attachments) {
            held = ids.at(held);
        }
        for (std::int64_t& owned : skin.joints) {
            owned = by(joints, owned);
        }
    }
    return made;
}

/**
 **/
std::string parted(const item::flat::Setup& setup, const std::set<std::int64_t>& moving) {
    const auto goes = [&setup, &moving](std::int64_t slot) { return moving.contains(setup.slot(slot)->joint); };
    for (const item::flat::Attachment& attachment : setup.attachments) {
        const std::string named = "the " + std::string(attachment.kind()) + " " + attachment.name + " of the slot " + setup.slot(attachment.slot)->name;
        const bool going = goes(attachment.slot);
        const auto parts = [&moving, going](std::int64_t joint) { return moving.contains(joint) != going; };
        if (std::ranges::any_of(attachment.joints(), parts)) {
            return named + " is bound to joints that would be in two figures";
        }
        const auto* const linked = std::get_if<item::flat::LinkedMesh>(&attachment.shape);
        if (linked != nullptr && goes(setup.attachment(linked->source)->slot) != going) {
            return named + " is linked to one that would be in another figure";
        }
        const auto* const mesh = std::get_if<item::flat::Mesh>(&attachment.shape);
        const auto apart = [&](const item::flat::Mesh::Weld& weld) { return goes(setup.attachment(weld.source)->slot) != going; };
        if (mesh != nullptr && std::ranges::any_of(mesh->welds, apart)) {
            return named + " is welded to one that would be in another figure";
        }
        const auto* const clip = std::get_if<item::flat::outline::Clipping>(&attachment.shape);
        if (clip != nullptr && clip->end != 0 && goes(clip->end) != going) {
            return named + " ends at a slot that would be in another figure";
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
            found->joints.insert(found->joints.end(), skin.joints.begin(), skin.joints.end());
        } else if (!skin.attachments.empty() || !skin.joints.empty()) {
            return v3d::type::fail("the skin '" + skin.name + "' " + (skin.attachments.empty() ? "owns one of its joints" : "holds what its slots show"));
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
item::flat::Attachment* attachmentNamed(item::flat::Setup* setup, std::int64_t slot, const std::string& name, std::int64_t skin) {
    const auto wanted = [slot, &name](const item::flat::Attachment& each) { return each.slot == slot && each.name == name; };
    const auto heldBy = [&](const item::flat::Skin& holder) -> item::flat::Attachment* {
        const auto held = std::ranges::find_if(setup->attachments, [&](const item::flat::Attachment& each) {
            return wanted(each) && std::ranges::find(holder.attachments, each.id) != holder.attachments.end();
        });
        return held == setup->attachments.end() ? nullptr : &*held;
    };
    const item::flat::Skin* const first = setup->skin(skin == 0 ? setup->worn : skin);
    item::flat::Attachment* const shown = first == nullptr ? nullptr : heldBy(*first);
    if (shown != nullptr || skin != 0) {
        return shown;
    }
    for (const item::flat::Skin& each : setup->skins) {
        if (item::flat::Attachment* const held = heldBy(each)) {
            return held;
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
