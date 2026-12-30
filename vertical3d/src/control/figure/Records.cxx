/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Records.h"

#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

#include "Record.h"

namespace v3d::editor::control::figure {

namespace {

namespace flat = scene::item::flat;

/**
 * The icon of each kind of attachment. A kind without one does not compile.
 **/
std::string iconOf(const flat::Region& /*shape*/) {
    return "icon:figure-region";
}

std::string iconOf(const flat::Mesh& /*shape*/) {
    return "icon:figure-mesh";
}

std::string iconOf(const flat::LinkedMesh& /*shape*/) {
    return "icon:figure-linked-mesh";
}

std::string iconOf(const flat::outline::Clipping& /*shape*/) {
    return "icon:figure-clip";
}

std::string iconOf(const flat::outline::BoundingBox& /*shape*/) {
    return "icon:figure-box";
}

std::string iconOf(const flat::outline::Point& /*shape*/) {
    return "icon:figure-point";
}

std::string iconOf(const flat::outline::Path& /*shape*/) {
    return "icon:figure-path";
}

bool holds(const flat::Skin& skin, std::int64_t attachment) {
    return std::ranges::find(skin.attachments, attachment) != skin.attachments.end();
}

};  // namespace

/**
 **/
std::vector<Record> attachmentsOf(const flat::Setup& setup, const flat::Slot& slot) {
    const flat::Skin& worn = setup.shown();
    const flat::Skin& first = setup.skins.front();
    const auto given = [&](const flat::Attachment& each) {
        if (each.slot != slot.id || holds(worn, each.id)) {
            return each.slot == slot.id;
        }
        return holds(first, each.id) && std::ranges::none_of(setup.attachments, [&](const flat::Attachment& other) {
            return other.slot == slot.id && other.name == each.name && holds(worn, other.id);
        });
    };
    std::vector<Record> made;
    for (const flat::Attachment& each : setup.attachments) {
        if (given(each)) {
            made.push_back({ .kind = Record::Kind::Attachment, .id = each.id, .name = each.name, .icon = std::visit([](const auto& shape) { return iconOf(shape); }, each.shape),
                .toggles = true, .shown = each.name == slot.shows, .slot = slot.id, .joint = slot.joint });
        }
    }
    return made;
}

/**
 **/
Record slotRecord(const flat::Setup& setup, const flat::Slot& slot) {
    const std::vector<Record> attachments = attachmentsOf(setup, slot);
    return { .kind = Record::Kind::Slot, .id = slot.id, .name = slot.name, .icon = "icon:figure-slot", .toggles = !attachments.empty(),
        .shown = std::ranges::any_of(attachments, &Record::shown), .slot = slot.id, .joint = slot.joint };
}

/**
 **/
std::vector<Record> slotsOf(const flat::Setup& setup, std::int64_t joint) {
    std::vector<Record> made;
    for (const flat::Slot& slot : setup.slots) {
        if (slot.joint == joint) {
            made.push_back(slotRecord(setup, slot));
        }
    }
    std::ranges::reverse(made);
    return made;
}

/**
 **/
std::vector<Record> skinsOf(const flat::Setup& setup) {
    std::vector<Record> made;
    made.reserve(setup.skins.size());
    for (const flat::Skin& skin : setup.skins) {
        made.push_back({ .kind = Record::Kind::Skin, .id = skin.id, .name = skin.name, .icon = "icon:figure-skin", .toggles = true,
            .shown = skin.id == setup.shown().id });
    }
    return made;
}

/**
 **/
Record skinsHeading() {
    return { .kind = Record::Kind::Skins, .name = "Skins", .icon = "icon:figure-skin", .shown = true };
}

};  // namespace v3d::editor::control::figure
