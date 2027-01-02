/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <api/brep/Index.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace v3d::editor::command::figure {

/**
 **/
void give(scene::Scene* scene, const scene::item::flat::Figure& figure, const scene::item::flat::Setup& setup) {
    scene::item::Components& chosen = scene->components();
    if (!scene::item::flat::outline::sameNumbers(figure.setup(), setup)) {
        chosen.clear(figure.id());
    } else if (const std::vector<v3d::brep::Index> edges = chosen.of(figure.id(), scene::item::Component::Edge); !edges.empty()) {
        chosen.replace(figure.id(), scene::item::Component::Edge, scene::item::flat::outline::carried(figure.setup(), setup, edges));
    }
    if (const auto given = scene->setup(figure.id(), setup); !given) {
        throw std::logic_error("a figure's kept records are refused: " + given.error().reason);
    }
}

/**
 **/
std::string lost(const Held& held) {
    const auto& [figure, before, after] = held;
    std::string linked;
    std::string bound;
    std::string clips;
    std::string welded;
    const auto name = [&after](std::string* names, const scene::item::flat::Attachment& each) {
        *names += (names->empty() ? "" : ", ") + each.name + " of the slot " + after.slot(each.slot)->name;
    };
    for (const scene::item::flat::Attachment& each : before.attachments) {
        if (after.slot(each.slot) == nullptr) {
            continue;
        }
        const scene::item::flat::Attachment* const left = after.attachment(each.id);
        const auto* const link = std::get_if<scene::item::flat::LinkedMesh>(&each.shape);
        if (left == nullptr && link != nullptr && after.attachment(link->source) == nullptr) {
            name(&linked, each);
        }
        if (left != nullptr && left->joints().size() < each.joints().size()) {
            name(&bound, each);
        }
        const auto* const clip = std::get_if<scene::item::flat::outline::Clipping>(&each.shape);
        if (left != nullptr && clip != nullptr && clip->end != 0 && after.slot(clip->end) == nullptr) {
            name(&clips, each);
        }
        const auto* const mesh = std::get_if<scene::item::flat::Mesh>(&each.shape);
        const auto gone = [&after](const scene::item::flat::Mesh::Weld& weld) { return after.attachment(weld.source) == nullptr; };
        if (left != nullptr && mesh != nullptr && std::ranges::any_of(mesh->welds, gone)) {
            name(&welded, each);
        }
    }
    return (linked.empty() ? "" : ". Meshes linked to what was removed went with it: " + linked) +
        (bound.empty() ? "" : ". No longer bound to a joint that was removed: " + bound) +
        (clips.empty() ? "" : ". Clips whose end slot was removed run to the front now: " + clips) +
        (welded.empty() ? "" : ". No longer welded to a mesh that was removed, with their weights kept: " + welded);
}

};  // namespace v3d::editor::command::figure
