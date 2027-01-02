/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <expected>

namespace v3d::editor::command::figure::mesh {

/**
 * The mesh an attachment is, when it has weight groups of its own to change.
 *
 * @param setup the setup the attachment is in
 * @return the mesh, which the attachment holds, or why there is none. A linked mesh is refused, and
 *         the reason names its source. Every other kind of attachment is refused as well
 **/
[[nodiscard]] std::expected<const scene::item::flat::Mesh*, v3d::type::Failure> weighable(const scene::item::flat::Setup& setup,
    const scene::item::flat::Attachment& attachment);

};  // namespace v3d::editor::command::figure::mesh
