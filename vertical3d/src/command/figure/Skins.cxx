/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skins.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <unordered_set>
#include <vector>

#include "Change.h"
#include "Held.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure {

namespace {

namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;
using Joints = std::vector<boost::shared_ptr<flat::Joint>>;
using SkinEdit = std::function<Checked(Change::Draft* draft, flat::Skin* skin)>;

/**
 * The skin a subject names, or the one the figure shows.
 **/
flat::Skin* skinOf(Change::Draft* draft) {
    const std::int64_t id = draft->skin == 0 ? draft->setup.shown().id : draft->skin;
    return &*std::ranges::find(draft->setup.skins, id, &flat::Skin::id);
}

/**
 * Make a change to a skin.
 **/
Change::Made ofSkin(const Change::Subject& subject, const std::string& name, const SkinEdit& edit) {
    return Change::make(subject, {}, name, [&edit](Change::Draft* draft) { return edit(draft, skinOf(draft)); });
}

/**
 * A name no skin of a setup has but the one of an id.
 **/
std::string available(const flat::Setup& setup, const std::string& wanted, std::int64_t id) {
    std::unordered_set<std::string> taken;
    for (const flat::Skin& skin : setup.skins) {
        if (skin.id != id) {
            taken.insert(skin.name);
        }
    }
    return scene::Scene::unused(wanted, taken);
}

bool holds(const std::vector<std::int64_t>& ids, std::int64_t id) {
    return std::ranges::find(ids, id) != ids.end();
}

/**
 * What a figure loses with a skin beyond what lost() tells: the slots that show nothing any more,
 * and the joints that no skin owns.
 * @return the sentences to follow what the change did, or nothing
 **/
std::string freed(const scene::Scene& scene, const flat::Skin& skin, const Held& held) {
    std::string slots;
    for (const flat::Slot& slot : held.after.slots) {
        if (slot.shows.empty() && !held.before.slot(slot.id)->shows.empty()) {
            slots += (slots.empty() ? "" : ", ") + slot.name;
        }
    }
    std::string joints;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const std::int64_t id = item->documentId();
        const bool owned = std::ranges::any_of(held.after.skins, [id](const flat::Skin& each) { return holds(each.joints, id); });
        if (holds(skin.joints, id) && !owned) {
            joints += (joints.empty() ? "" : ", ") + item->name();
        }
    }
    return (slots.empty() ? "" : ". Slots that show nothing now: " + slots) + (joints.empty() ? "" : ". Joints that are there with every skin now: " + joints);
}

/**
 * Whether some joints are given, and all are the figure's.
 **/
Checked standing(const Change::Subject& subject, const Joints& joints) {
    if (joints.empty()) {
        return v3d::type::fail("joints of the figure are given, and there were none");
    }
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        if (!joint || scene::figureWith(*subject.scene, joint) != subject.figure) {
            return v3d::type::fail((joint ? joint->name() : std::string("what was given")) + " is not a joint of " + subject.figure->name());
        }
    }
    return {};
}

/**
 * How many joints there are, in words.
 **/
std::string counted(const Joints& joints) {
    return std::to_string(joints.size()) + (joints.size() == 1 ? " joint" : " joints");
}

};  // namespace

/**
 **/
Change::Made addSkin(const Change::Subject& subject, const std::string& name) {
    const Change::Subject figure{ .scene = subject.scene, .figure = subject.figure };
    return Change::make(figure, {}, "add skin", [&name](Change::Draft* draft) -> Checked {
        const std::string unique = available(draft->setup, name.empty() ? "skin" : name, 0);
        draft->setup.skins.push_back({ .id = draft->next++, .name = unique });
        draft->said = "added the skin " + unique;
        return {};
    });
}

/**
 **/
Change::Made removeSkin(const Change::Subject& subject) {
    return ofSkin(subject, "remove skin", [&subject](Change::Draft* draft, const flat::Skin* skin) -> Checked {
        if (skin == &draft->setup.skins.front()) {
            return v3d::type::fail(skin->name + " is the default skin, which every figure has");
        }
        const flat::Skin gone = *skin;
        const std::size_t before = draft->setup.attachments.size();
        draft->setup.withoutSkin(gone.id);
        const std::size_t regions = before - draft->setup.attachments.size();
        const Held held{ .figure = subject.figure, .before = subject.figure->setup(), .after = draft->setup };
        draft->said = "removed the skin " + gone.name + " from " + subject.figure->name() +
            (regions == 0 ? "" : ", with " + std::to_string(regions) + (regions == 1 ? " region" : " regions")) + lost(held) + freed(*subject.scene, gone, held);
        return {};
    });
}

/**
 **/
Change::Made duplicateSkin(const Change::Subject& subject, const std::string& name) {
    return ofSkin(subject, "duplicate skin", [&name](Change::Draft* draft, const flat::Skin* skin) -> Checked {
        flat::Skin copy = *skin;
        copy.id = draft->next++;
        copy.name = available(draft->setup, name.empty() ? skin->name : name, 0);
        draft->said = "copied the skin " + skin->name + " as " + copy.name;
        draft->setup.skins.insert(draft->setup.skins.begin() + (skin - draft->setup.skins.data()) + 1, copy);
        return {};
    });
}

/**
 **/
Change::Made renameSkin(const Change::Subject& subject, const std::string& name) {
    return ofSkin(subject, "rename skin", [&name](Change::Draft* draft, flat::Skin* skin) -> Checked {
        if (name.empty()) {
            return v3d::type::fail("a name is given");
        }
        const std::string was = skin->name;
        skin->name = available(draft->setup, name, skin->id);
        draft->said = "renamed the skin " + was + " to " + skin->name;
        return {};
    });
}

/**
 **/
Change::Made reorderSkin(const Change::Subject& subject, std::size_t place) {
    return ofSkin(subject, "reorder skin", [place](Change::Draft* draft, const flat::Skin* skin) -> Checked {
        std::vector<flat::Skin>& skins = draft->setup.skins;
        if (skin == &skins.front() || place == 0) {
            return v3d::type::fail(skins.front().name + " is the default skin, which stays the first");
        }
        if (place >= skins.size()) {
            return v3d::type::fail("the last skin is at place " + std::to_string(skins.size() - 1));
        }
        const flat::Skin moved = *skin;
        skins.erase(skins.begin() + (skin - skins.data()));
        skins.insert(skins.begin() + static_cast<std::ptrdiff_t>(place), moved);
        draft->said = "moved the skin " + moved.name + " to place " + std::to_string(place);
        return {};
    });
}

/**
 **/
Change::Made wearSkin(const Change::Subject& subject) {
    return Change::make(subject, {}, "wear skin", [&subject](Change::Draft* draft) -> Checked {
        const flat::Skin& first = draft->setup.skins.front();
        const std::int64_t id = draft->skin == 0 ? first.id : draft->skin;
        if (draft->setup.shown().id != id) {
            draft->setup.worn = id == first.id ? 0 : id;
        }
        draft->said = "put the skin " + draft->setup.shown().name + " on " + subject.figure->name();
        return {};
    });
}

/**
 **/
Change::Made putInSkin(const Change::Subject& subject, const std::string& into) {
    return Change::ofRegion(subject, {}, "put in skin", [&](Change::Draft* draft, const flat::Slot* slot, const flat::Attachment* region) -> Checked {
        const auto skin = std::ranges::find(draft->setup.skins, into, &flat::Skin::name);
        if (skin == draft->setup.skins.end()) {
            return v3d::type::fail(into.empty() ? "a skin to put it in is given" : subject.figure->name() + " has no skin called " + into);
        }
        if (holds(skin->attachments, region->id)) {
            return {};
        }
        if (scene::attachmentNamed(&draft->setup, slot->id, region->name, skin->id) != nullptr) {
            return v3d::type::fail("the skin " + into + " has another " + region->name + " in the slot " + slot->name);
        }
        skin->attachments.push_back(region->id);
        draft->said = "put " + region->name + " of the slot " + slot->name + " in the skin " + into;
        return {};
    });
}

/**
 **/
Change::Made takeFromSkin(const Change::Subject& subject) {
    Change::Subject from = subject;
    if (from.skin.empty() && from.figure) {
        from.skin = from.figure->setup().shown().name;
    }
    return Change::ofRegion(from, {}, "take from skin", [](Change::Draft* draft, const flat::Slot* slot, const flat::Attachment* region) -> Checked {
        const std::int64_t id = region->id;
        const auto holders = std::ranges::count_if(draft->setup.skins, [id](const flat::Skin& each) { return holds(each.attachments, id); });
        if (holders == 1) {
            return v3d::type::fail("no other skin holds " + region->name + " of the slot " + slot->name + ", so put it in another first, or remove it");
        }
        flat::Skin* const skin = skinOf(draft);
        std::erase(skin->attachments, id);
        draft->said = "took " + region->name + " of the slot " + slot->name + " from the skin " + skin->name;
        return {};
    });
}

/**
 **/
Change::Made ownJoints(const Change::Subject& subject, const Joints& joints) {
    return ofSkin(subject, "own joints", [&](Change::Draft* draft, flat::Skin* skin) {
        return standing(subject, joints).transform([&]() {
            for (const boost::shared_ptr<flat::Joint>& joint : joints) {
                if (!holds(skin->joints, joint->documentId())) {
                    skin->joints.push_back(joint->documentId());
                }
            }
            draft->said = "gave " + counted(joints) + " to the skin " + skin->name;
        });
    });
}

/**
 **/
Change::Made disownJoints(const Change::Subject& subject, const Joints& joints) {
    return ofSkin(subject, "disown joints", [&](Change::Draft* draft, flat::Skin* skin) {
        return standing(subject, joints).transform([&]() {
            for (const boost::shared_ptr<flat::Joint>& joint : joints) {
                std::erase(skin->joints, joint->documentId());
            }
            draft->said = "took " + counted(joints) + " from the skin " + skin->name;
        });
    });
}

};  // namespace v3d::editor::command::figure
