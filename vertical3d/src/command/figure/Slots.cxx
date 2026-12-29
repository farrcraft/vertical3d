/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Slots.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/bone/Carry.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

#include "Change.h"
#include "Held.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::figure {

namespace {

namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;

/**
 * A name no slot of a setup has but the one of an id.
 **/
std::string available(const flat::Setup& setup, const std::string& wanted, std::int64_t id) {
    std::unordered_set<std::string> taken;
    for (const flat::Slot& slot : setup.slots) {
        if (slot.id != id) {
            taken.insert(slot.name);
        }
    }
    return scene::Scene::unused(wanted, taken);
}

/**
 * Whether a joint is one of the figure's.
 **/
Checked standing(const Change::Subject& subject, const boost::shared_ptr<flat::Joint>& joint) {
    if (!joint || scene::figureWith(*subject.scene, joint) != subject.figure) {
        return v3d::type::fail((joint ? joint->name() : std::string("what was given")) + " is not a joint of " + subject.figure->name());
    }
    return {};
}

/**
 * Change a slot's regions so that they stay where they are on another joint.
 * @param joint the other joint's document id
 * @return whether they all do, or whether some would need a shear, or why none can
 **/
std::expected<bool, v3d::type::Failure> keep(const scene::Scene& scene, const flat::Slot& slot, std::int64_t joint, flat::Setup* setup) {
    const glm::mat3 from = scene::standsAt(scene, slot.joint);
    const glm::mat3 to = scene::standsAt(scene, joint);
    if (glm::determinant(to) == 0.0F || glm::determinant(from) == 0.0F) {
        return v3d::type::fail("its parts cannot stay where they are, since a joint is scaled to nothing");
    }
    return bone::carry(setup, slot.id, flat::undone(to) * from);
}

/**
 * Slots in words, by their names: "the slot a", or "the slots a, b".
 **/
std::string called(const std::vector<flat::Slot>& slots) {
    std::string names;
    for (const flat::Slot& slot : slots) {
        names += (names.empty() ? "" : ", ") + slot.name;
    }
    return (slots.size() == 1 ? "the slot " : "the slots ") + names;
}

/**
 * Take slots out of a figure's draft.
 **/
Checked takeOut(const Change::Subject& subject, const std::set<std::int64_t>& slots, Change::Draft* draft) {
    const auto taken = [&slots](const flat::Slot& each) { return slots.contains(each.id); };
    const std::vector<flat::Slot> gone = scene::slotsOf(draft->setup, taken).slots;
    if (gone.empty()) {
        return v3d::type::fail(subject.figure->name() + " has no such slot");
    }
    draft->setup.withoutSlots(taken);
    draft->said = "removed " + called(gone) + " from " + subject.figure->name() +
        lost({ .figure = subject.figure, .before = subject.figure->setup(), .after = draft->setup });
    return {};
}

/**
 * Copy slots of a figure's draft, in front of the frontmost of them.
 * @param name what the copy of the only one is called, or empty for the slot's own name
 **/
Checked copyInFront(const std::set<std::int64_t>& slots, const std::string& name, Change::Draft* draft) {
    const auto taken = [&slots](const flat::Slot& each) { return slots.contains(each.id); };
    const flat::Setup originals = scene::slotsOf(draft->setup, taken);
    if (originals.slots.empty()) {
        return v3d::type::fail("a slot of the figure is given");
    }
    flat::Setup copies = scene::renumbered(originals, {}, &draft->next);
    if (!name.empty()) {
        copies.slots.front().name = name;
    }
    std::size_t place = 0;
    for (std::size_t at = 0; at < draft->setup.slots.size(); at++) {
        place = taken(draft->setup.slots[at]) ? at + 1 : place;
    }
    return scene::join(&draft->setup, copies, place).transform([&]() {
        const auto first = draft->setup.slots.begin() + static_cast<std::ptrdiff_t>(place);
        std::string names;
        for (const flat::Slot& slot : std::vector<flat::Slot>(first, first + static_cast<std::ptrdiff_t>(copies.slots.size()))) {
            names += (names.empty() ? "" : ", ") + slot.name;
        }
        draft->said = "copied " + called(originals.slots) + " as " + names;
    });
}

};  // namespace

/**
 **/
Change::Made addSlot(const Change::Subject& subject, const boost::shared_ptr<flat::Joint>& joint, const std::string& name) {
    return Change::make(subject, {}, "add slot", [&](Change::Draft* draft) {
        return standing(subject, joint).transform([&]() {
            const std::string unique = available(draft->setup, name.empty() ? joint->rigName() : name, 0);
            draft->setup.slots.push_back({ .id = draft->next++, .name = unique, .joint = joint->documentId() });
            draft->said = "added the slot " + unique + " to " + joint->name();
        });
    });
}

/**
 **/
Change::Made removeSlot(const Change::Subject& subject) {
    return Change::ofSlot(subject, {}, "remove slot", [&subject](Change::Draft* draft, const flat::Slot* slot) { return takeOut(subject, { slot->id }, draft); });
}

/**
 **/
Change::Made removeSlots(const Change::Subject& subject, const std::set<std::int64_t>& slots) {
    return Change::make(subject, {}, "remove slot", [&](Change::Draft* draft) { return takeOut(subject, slots, draft); });
}

/**
 **/
Change::Made duplicateSlot(const Change::Subject& subject, const std::string& name) {
    return Change::ofSlot(subject, {}, "duplicate slot", [&](Change::Draft* draft, const flat::Slot* slot) { return copyInFront({ slot->id }, name, draft); });
}

/**
 **/
Change::Made duplicateSlots(const Change::Subject& subject, const std::set<std::int64_t>& slots) {
    return Change::make(subject, {}, "duplicate slot", [&slots](Change::Draft* draft) { return copyInFront(slots, {}, draft); });
}

/**
 **/
Change::Made renameSlot(const Change::Subject& subject, const std::string& name) {
    return Change::ofSlot(subject, {}, "rename slot", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        if (name.empty()) {
            return v3d::type::fail("a name is given");
        }
        slot->name = available(draft->setup, name, slot->id);
        draft->said = "renamed the slot " + subject.slot + " to " + slot->name;
        return {};
    });
}

/**
 **/
Change::Made moveSlot(const Change::Subject& subject, const boost::shared_ptr<flat::Joint>& joint, bool keepPlace) {
    return Change::ofSlot(subject, {}, "move slot", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        if (Checked checked = standing(subject, joint); !checked || slot->joint == joint->documentId()) {
            return checked;
        }
        draft->said = "put the slot " + subject.slot + " on " + joint->name();
        if (keepPlace) {
            const std::expected<bool, v3d::type::Failure> kept = keep(*subject.scene, *slot, joint->documentId(), &draft->setup);
            if (!kept) {
                return std::unexpected(kept.error());
            }
            draft->said += *kept ? ", keeping its parts in place" : ", keeping its parts in place but for a shear they cannot hold";
        }
        slot->joint = joint->documentId();
        return {};
    });
}

/**
 **/
Change::Made reorderSlot(const Change::Subject& subject, std::size_t place) {
    return Change::ofSlot(subject, {}, "reorder slot", [&](Change::Draft* draft, const flat::Slot* slot) -> Checked {
        if (place >= draft->setup.slots.size()) {
            return v3d::type::fail(subject.figure->name() + " has " + std::to_string(draft->setup.slots.size()) + " slots, and the back one is at place 0");
        }
        const flat::Slot moved = *slot;
        draft->setup.slots.erase(draft->setup.slots.begin() + (slot - draft->setup.slots.data()));
        draft->setup.slots.insert(draft->setup.slots.begin() + static_cast<std::ptrdiff_t>(place), moved);
        draft->said = "moved the slot " + subject.slot + " to place " + std::to_string(place) + " in the draw order";
        return {};
    });
}

/**
 **/
Change::Made colourSlot(const Change::Subject& subject, const glm::vec4& colour) {
    return Change::ofSlot(subject, {}, "color slot", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        slot->colour = colour;
        draft->said = "colored the slot " + subject.slot;
        return {};
    });
}

/**
 **/
Change::Made darkenSlot(const Change::Subject& subject, const std::optional<glm::vec3>& dark) {
    return Change::ofSlot(subject, {}, "dark color", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        slot->dark = dark;
        draft->said = dark ? "gave the slot " + subject.slot + " a dark color" : "took the dark color from the slot " + subject.slot;
        return {};
    });
}

/**
 **/
Change::Made blendSlot(const Change::Subject& subject, flat::Blend blend) {
    return Change::ofSlot(subject, {}, "blend slot", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        slot->blend = blend;
        draft->said = "made the slot " + subject.slot + " blend as " + std::string(flat::name(blend));
        return {};
    });
}

/**
 **/
Change::Made showInSlot(const Change::Subject& subject, const std::string& name) {
    return Change::ofSlot(subject, {}, "show in slot", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        if (!name.empty() && !scene::gives(draft->setup, slot->id, name)) {
            return v3d::type::fail("no skin gives the slot " + subject.slot + " anything called " + name);
        }
        slot->shows = name;
        draft->said = "made the slot " + subject.slot + " show " + (name.empty() ? std::string("nothing") : name);
        return {};
    });
}

};  // namespace v3d::editor::command::figure
