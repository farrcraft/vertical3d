/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paintable.h"

#include <api/animation/rig/Part.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <expected>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::tool {

namespace {

using Chosen = selection::ChosenSlots::Chosen;

/**
 * The slots chosen in every figure of a scene.
 **/
std::vector<Chosen> chosenIn(const scene::Scene& scene, const selection::ChosenSlots& slots) {
    std::vector<Chosen> chosen;
    for (const boost::shared_ptr<scene::item::flat::Figure>& figure : scene::figuresOf(scene)) {
        const std::vector<Chosen> own = slots.of(scene, *figure);
        chosen.insert(chosen.end(), own.begin(), own.end());
    }
    return chosen;
}

/**
 * The meshes that the slots which may be painted show.
 * @param chosen the one chosen slot, or null for those on what is selected
 **/
std::vector<Paintable> shownBy(const std::vector<view::figure::Posed>& figures, const Chosen* chosen) {
    std::vector<Paintable> found;
    for (const view::figure::Posed& posed : figures) {
        for (const v3d::animation::rig::Part& part : posed.parts) {
            if (part.kind != v3d::animation::rig::Part::Kind::Mesh || (chosen == nullptr && !posed.open(part.slot))) {
                continue;
            }
            const Paintable each{ .posed = &posed, .part = &part };
            const scene::item::flat::Attachment& shown = each.attachment();
            if (chosen == nullptr || (chosen->slot == shown.slot && (chosen->attachment == 0 || chosen->attachment == shown.id))) {
                found.push_back(each);
            }
        }
    }
    return found;
}

};  // namespace

/**
 **/
const scene::item::flat::Attachment& Paintable::attachment() const {
    return posed->figure->setup().attachments[part->attachment];
}

/**
 **/
std::expected<Paintable, v3d::type::Failure> paintable(const scene::Scene& scene, const std::vector<view::figure::Posed>& figures,
    const selection::ChosenSlots& slots) {
    const std::vector<boost::shared_ptr<scene::item::Mesh>> meshes = scene.selected<scene::item::Mesh>();
    const std::vector<Chosen> chosen = chosenIn(scene, slots);
    if (!meshes.empty()) {
        if (meshes.size() > 1 || !chosen.empty()) {
            return v3d::type::fail(chosen.empty() ? "Select one mesh to paint" : "Select a mesh or choose a slot to paint, and not both");
        }
        if (!scene.shown(meshes.front()->id()).views) {
            return v3d::type::fail("Select a mesh to paint");
        }
        return Paintable{ .mesh = meshes.front() };
    }
    if (chosen.size() > 1) {
        return v3d::type::fail("Choose one slot to paint");
    }
    const std::vector<Paintable> found = shownBy(figures, chosen.empty() ? nullptr : &chosen.front());
    if (found.size() != 1) {
        if (!chosen.empty()) {
            return v3d::type::fail("Choose a slot that shows a mesh to paint");
        }
        return v3d::type::fail(found.empty() ? "Select a mesh to paint" : "Choose the slot of a mesh to paint");
    }
    return found.front();
}

};  // namespace v3d::editor::tool
