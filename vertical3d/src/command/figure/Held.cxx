/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Held.h"

#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <stdexcept>
#include <string>
#include <variant>

namespace v3d::editor::command::figure {

/**
 **/
void give(scene::Scene* scene, const scene::item::flat::Figure& figure, const scene::item::flat::Setup& setup) {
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
        const auto* const was = std::get_if<scene::item::flat::Mesh>(&each.shape);
        const auto* const is = left == nullptr ? nullptr : std::get_if<scene::item::flat::Mesh>(&left->shape);
        if (was != nullptr && is != nullptr && is->binds.size() < was->binds.size()) {
            name(&bound, each);
        }
    }
    return (linked.empty() ? "" : ". Meshes linked to what was removed went with it: " + linked) +
        (bound.empty() ? "" : ". Meshes are no longer bound to a joint that was removed: " + bound);
}

};  // namespace v3d::editor::command::figure
