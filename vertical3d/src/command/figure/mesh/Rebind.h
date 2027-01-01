/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <string>

namespace v3d::editor::command::figure::mesh {

/**
 * Bind the meshes that welds join to one at the pose the one was bound at. Each keeps the joints it
 * has, and one that is bound to none stays so.
 *
 * A mesh that a weld holds to it is bound where the two meet, so the seam is closed whatever the
 * pose is. Any other is bound where its slot stands at the current frame. Where the welds would
 * hold more points with every mesh where its slot stands, they are all bound there.
 *
 * @param before what the figure held before the one was bound
 * @param mesh the id of the one
 * @param setup what the figure holds with it bound at the current frame, which receives the binds
 * @return a sentence that names the meshes whose binds changed, or nothing when none did. It is a
 *         refusal where a joint of one is scaled to nothing
 **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> rebindWelded(const scene::Scene& scene, const scene::item::flat::Setup& before, std::int64_t mesh,
    scene::item::flat::Setup* setup);

};  // namespace v3d::editor::command::figure::mesh
