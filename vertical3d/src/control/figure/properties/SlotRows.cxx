/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SlotRows.h"

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/Record.h>
#include <vertical3d/src/control/figure/Records.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/RigNames.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Parts.h"
#include "Widgets.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::properties {

namespace {

namespace flat = scene::item::flat;

};  // namespace

/**
 **/
SlotRows::SlotRows(const Parts& parts) :
    parts_(parts),
    edits_(parts.document, parts.report) {
}

/**
 **/
void SlotRows::draw(v3d::ui::Immediate* ui, const boost::shared_ptr<flat::Figure>& figure, const flat::Slot& slot) {
    const Subject subject{ .scene = parts_.document->scene(), .figure = figure, .slot = slot.name };
    if (const std::optional<std::string> named = name_.draw(ui, "Name", { .id = "slot " + std::to_string(slot.id), .name = slot.name })) {
        parts_.live->finish();
        edits_.rename(figure, { .kind = Record::Kind::Slot, .id = slot.id, .name = slot.name, .slot = slot.id }, *named);
        // what is drawn under the old name has no record to change
        return;
    }
    choices(ui, subject, slot);
    colours(ui, subject, slot);
}

/**
 **/
void SlotRows::choices(v3d::ui::Immediate* ui, const Subject& subject, const flat::Slot& slot) const {
    const Widgets widgets(ui, parts_.live, "slot " + std::to_string(slot.id));
    const scene::FlatJoints joints = scene::flatJoints(*subject.scene, subject.figure);
    std::vector<std::string> names;
    std::size_t chosen = 0;
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        chosen = joint->documentId() == slot.joint ? names.size() : chosen;
        names.push_back(joint->name());
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Joint", chosen, names)) {
        edits_.put(subject.figure, { .kind = Record::Kind::Slot, .id = slot.id, .name = slot.name, .slot = slot.id }, joints[*picked]);
    }

    names = { "Nothing" };
    chosen = 0;
    for (const Record& each : attachmentsOf(subject.figure->setup(), slot)) {
        chosen = each.shown ? names.size() : chosen;
        names.push_back(each.name);
    }
    // the skin worn gives nothing of the name, and another skin does
    if (chosen == 0 && !slot.shows.empty()) {
        chosen = names.size();
        names.push_back(slot.shows);
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Shows", chosen, names)) {
        parts_.report(parts_.document->figure(command::figure::showInSlot(subject, *picked == 0 ? std::string() : names[*picked])));
    }

    names.clear();
    chosen = 0;
    for (const flat::Blend each : flat::BLENDS) {
        chosen = each == slot.blend ? names.size() : chosen;
        names.push_back(Widgets::titled(flat::name(each)));
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Blend", chosen, names)) {
        parts_.report(parts_.document->figure(command::figure::blendSlot(subject, flat::BLENDS[*picked])));
    }
}

/**
 **/
void SlotRows::colours(v3d::ui::Immediate* ui, const Subject& subject, const flat::Slot& slot) const {
    const Widgets widgets(ui, parts_.live, "slot " + std::to_string(slot.id));
    widgets.colour(slot.colour, [&subject](const glm::vec4& value) { return LiveChange::stepOf(subject, command::figure::colourSlot(subject, value)); });
    if (const std::optional<bool> dark = widgets.flag("Two-Colour Tint", slot.dark.has_value())) {
        // black leaves the slot's look as it is until another is chosen
        parts_.report(parts_.document->figure(command::figure::darkenSlot(subject, *dark ? std::optional(glm::vec3(0.0F)) : std::nullopt)));
    }
    if (slot.dark) {
        widgets.swatch("Dark Colour", *slot.dark, [&subject](const glm::vec3& value) { return LiveChange::stepOf(subject, command::figure::darkenSlot(subject, value)); });
    }
}

};  // namespace v3d::editor::control::figure::properties
