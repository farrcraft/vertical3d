/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Weighable.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <expected>
#include <string>
#include <variant>

namespace v3d::editor::command::figure::mesh {

/**
 **/
std::expected<const scene::item::flat::Mesh*, v3d::type::Failure> weighable(const scene::item::flat::Setup& setup,
    const scene::item::flat::Attachment& attachment) {
    if (const auto* const linked = std::get_if<scene::item::flat::LinkedMesh>(&attachment.shape)) {
        const scene::item::flat::Attachment& source = *setup.attachment(linked->source);
        return v3d::type::fail(attachment.name + " is linked to " + source.name + " of the slot " + setup.slot(source.slot)->name + ", which is weighed instead");
    }
    const auto* const mesh = std::get_if<scene::item::flat::Mesh>(&attachment.shape);
    if (mesh == nullptr) {
        return v3d::type::fail(attachment.name + " is a " + std::string(attachment.kind()) + " and not a mesh");
    }
    return mesh;
}

};  // namespace v3d::editor::command::figure::mesh
