/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Database.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Scene.h>

#include <cstdint>
#include <expected>

namespace v3d::editor::store::internal {

/**
 * Every material a document holds. A document from before materials holds none.
 *
 * @param version the version of the document's tables
 * @return nothing, or a failure that names the material that cannot be read
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> loadMaterials(v3d::database::Database* database, std::int32_t version, Loaded* loaded);

/**
 * Write each material that is new or differs from the one saved, and delete each saved one the
 * scene no longer holds.
 *
 * @param saved the materials as the document holds them, which are none for a whole write
 * @param after the materials as the document will hold them once this commits
 * @return nothing, or a failure. A material that would not read back as it is, such as one with a
 *         number that is not finite, is refused by name
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> storeMaterials(v3d::database::Database* database, const scene::Scene& scene,
    const store::Scene::SavedMaterials& saved, store::Scene::SavedMaterials* after, store::Scene::Written* written);

};  // namespace v3d::editor::store::internal
