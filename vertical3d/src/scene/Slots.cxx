/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slots.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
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
#include <string>
#include <unordered_set>
#include <vector>

namespace v3d::editor::scene {

/**
 **/
item::flat::Setup slotsOf(const item::flat::Setup& setup, const std::function<bool(const item::flat::Slot& slot)>& taken) {
    item::flat::Setup found = setup;
    std::erase_if(found.slots, [&taken](const item::flat::Slot& slot) { return !taken(slot); });
    // no slot stands on joint 0, so this drops only what has lost its slot
    found.withoutJoints({ 0 });
    return found;
}

/**
 **/
item::flat::Setup renumbered(const item::flat::Setup& setup, const std::map<std::int64_t, std::int64_t>& joints, std::int64_t* next) {
    item::flat::Setup made = setup;
    std::map<std::int64_t, std::int64_t> ids;
    for (item::flat::Slot& slot : made.slots) {
        ids[slot.id] = *next;
        slot.id = (*next)++;
        const auto joint = joints.find(slot.joint);
        slot.joint = joint == joints.end() ? slot.joint : joint->second;
    }
    for (item::flat::Attachment& attachment : made.attachments) {
        ids[attachment.id] = *next;
        attachment.id = (*next)++;
        attachment.slot = ids.at(attachment.slot);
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
