/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rows.h"

#include <api/animation/rig/Part.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/control/figure/Records.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "Row.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::order {

namespace {

namespace flat = scene::item::flat;
using Kind = v3d::animation::rig::Part::Kind;

/**
 * The slots whose parts are of a kind.
 **/
std::set<std::int64_t> slotsWith(const view::figure::Posed* posed, Kind kind) {
    std::set<std::int64_t> slots;
    if (posed != nullptr) {
        for (const v3d::animation::rig::Part& part : posed->parts) {
            if (part.kind == kind) {
                slots.insert(posed->rig->slots.ids()[part.slot]);
            }
        }
    }
    return slots;
}

};  // namespace

/**
 **/
std::vector<Row> rows(const scene::Scene& scene, const flat::Figure& figure, const command::figure::order::Order& order, const view::figure::Posed* posed) {
    const std::set<std::int64_t> starts = slotsWith(posed, Kind::ClipStart);
    const std::set<std::int64_t> ends = slotsWith(posed, Kind::ClipEnd);
    std::map<std::int64_t, bool> joints;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        if (item->kind() == scene::item::Item::Kind::Joint2D) {
            joints[item->documentId()] = scene.shown(item->id()).views;
        }
    }
    const flat::Setup& setup = figure.setup();
    std::vector<Row> made;
    bool clipping = false;
    for (const std::int64_t id : order) {
        const flat::Slot* const slot = setup.slot(id);
        if (slot == nullptr) {
            continue;
        }
        Row row{ .record = slotRecord(setup, *slot), .blend = slot->blend, .clipStarts = starts.contains(id), .clipEnds = ends.contains(id), .clipped = clipping };
        row.hidden = !row.record.shown || !joints[slot->joint];
        // a clip ends after its last slot, which it clips as well
        clipping = (clipping || row.clipStarts) && !row.clipEnds;
        made.push_back(row);
    }
    std::ranges::reverse(made);
    return made;
}

};  // namespace v3d::editor::control::figure::order
