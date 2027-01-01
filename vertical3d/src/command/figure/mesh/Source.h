/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Named.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Setup.h>

#include <expected>

namespace v3d::editor::command::figure::mesh {

/**
 * The mesh a name stands for, when another mesh takes something from it. A linked mesh stands for
 * its source.
 *
 * @return the attachment, whose shape is a flat::Mesh and which a change to the setup ends, or why
 *         there is none
 **/
[[nodiscard]] std::expected<const scene::item::flat::Attachment*, v3d::type::Failure> sourceOf(scene::item::flat::Setup* setup, const Named& named);

};  // namespace v3d::editor::command::figure::mesh
