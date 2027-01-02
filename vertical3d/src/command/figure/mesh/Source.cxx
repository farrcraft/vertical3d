/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Source.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <expected>
#include <variant>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace flat = scene::item::flat;

};  // namespace

/**
 **/
std::expected<const flat::Attachment*, v3d::type::Failure> sourceOf(flat::Setup* setup, const Named& named) {
    const auto slot = std::ranges::find(setup->slots, named.slot, &flat::Slot::name);
    const flat::Skin* const skin = setup->skin(named.skin);
    if (skin == nullptr && !named.skin.empty()) {
        return v3d::type::fail("there is no skin called " + named.skin);
    }
    const flat::Attachment* const found = slot == setup->slots.end() ? nullptr
        : scene::attachmentNamed(setup, slot->id, named.region, skin == nullptr ? 0 : skin->id);
    if (found == nullptr) {
        return v3d::type::fail("there is no slot called " + named.slot + " with a region called " + named.region +
            (named.skin.empty() ? "" : " in the skin " + named.skin));
    }
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&found->shape)) {
        return setup->attachment(linked->source);
    }
    if (!std::holds_alternative<flat::Mesh>(found->shape)) {
        return v3d::type::fail(found->name + " is not a mesh");
    }
    return found;
}

};  // namespace v3d::editor::command::figure::mesh
