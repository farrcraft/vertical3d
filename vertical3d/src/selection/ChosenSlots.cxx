/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChosenSlots.h"

#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::selection {

namespace {

namespace flat = scene::item::flat;

/**
 * The document id of the joint a slot stands on, or 0 when no figure has the slot.
 **/
std::int64_t jointOf(const scene::Scene& scene, std::int64_t slot) {
    for (const boost::shared_ptr<flat::Figure>& figure : scene::figuresOf(scene)) {
        if (const flat::Slot* const found = figure->setup().slot(slot)) {
            return found->joint;
        }
    }
    return 0;
}

};  // namespace

/**
 **/
const std::vector<ChosenSlots::Chosen>& ChosenSlots::all() const noexcept {
    return chosen_;
}

/**
 **/
std::vector<ChosenSlots::Chosen> ChosenSlots::of(const scene::Scene& scene, const flat::Figure& figure) const {
    std::set<std::int64_t> selected;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.selection()) {
        selected.insert(item->documentId());
    }
    const flat::Setup& setup = figure.setup();
    std::vector<Chosen> held;
    for (const Chosen& each : chosen_) {
        const flat::Slot* const slot = setup.slot(each.slot);
        if (slot == nullptr || !selected.contains(slot->joint)) {
            continue;
        }
        const flat::Attachment* const attachment = setup.attachment(each.attachment);
        held.push_back({ .slot = each.slot, .attachment = attachment != nullptr && attachment->slot == each.slot ? each.attachment : 0,
            .joint = slot->joint });
    }
    return held;
}

/**
 **/
bool ChosenSlots::has(std::int64_t slot) const {
    return std::ranges::find(chosen_, slot, &Chosen::slot) != chosen_.end();
}

/**
 **/
void ChosenSlots::click(scene::Scene* scene, const Chosen& clicked, bool adding) {
    prune(*scene);
    const std::int64_t standsOn = jointOf(*scene, clicked.slot);
    const auto joint = std::ranges::find_if(scene->items(),
        [standsOn](const boost::shared_ptr<scene::item::Item>& item) { return item->documentId() == standsOn; });
    if (standsOn == 0 || joint == scene->items().end()) {
        return;
    }
    const Chosen chosen{ .slot = clicked.slot, .attachment = clicked.attachment, .joint = standsOn };
    if (!adding) {
        scene->deselect();
        (*joint)->selected(true);
        chosen_ = { chosen };
        return;
    }
    const auto held = std::ranges::find(chosen_, clicked.slot, &Chosen::slot);
    if (held == chosen_.end()) {
        (*joint)->selected(true);
        chosen_.push_back(chosen);
        return;
    }
    if (clicked.attachment != 0 && held->attachment != clicked.attachment) {
        held->attachment = clicked.attachment;
        return;
    }
    chosen_.erase(held);
    (*joint)->selected(std::ranges::any_of(chosen_, [&](const Chosen& other) { return jointOf(*scene, other.slot) == standsOn; }));
}

/**
 **/
void ChosenSlots::clear() noexcept {
    chosen_.clear();
}

/**
 **/
void ChosenSlots::prune(const scene::Scene& scene) {
    if (chosen_.empty()) {
        return;
    }
    std::vector<Chosen> standing;
    for (const boost::shared_ptr<flat::Figure>& figure : scene::figuresOf(scene)) {
        const std::vector<Chosen> held = of(scene, *figure);
        standing.insert(standing.end(), held.begin(), held.end());
    }
    const scene::Items selected = scene.selection();
    std::vector<Chosen> kept;
    for (const Chosen& each : chosen_) {
        const auto held = std::ranges::find(standing, each.slot, &Chosen::slot);
        const auto itsJoint = [&each](const boost::shared_ptr<scene::item::Item>& item) { return item->documentId() == each.joint; };
        if (held != standing.end()) {
            kept.push_back(*held);
        } else if (jointOf(scene, each.slot) == 0 && std::ranges::any_of(selected, itsJoint)) {
            // a deleted slot, which an undo can bring back
            kept.push_back(each);
        }
    }
    chosen_ = kept;
}

};  // namespace v3d::editor::selection
