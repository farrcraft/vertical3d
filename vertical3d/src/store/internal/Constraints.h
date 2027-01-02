/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Database.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/Scene.h>

#include <cstdint>
#include <expected>

namespace v3d::editor::store::internal {

/**
 * Every constraint a document holds, in their order, once its items are read. A document from
 * before constraints holds none. The first item each poses is given its numbers, which its curves
 * can then drive.
 *
 * @param version the version of the document's tables
 * @return nothing, or a failure that names the constraint that cannot be read
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> loadConstraints(v3d::database::Database* database, std::int32_t version, Loaded* loaded);

/**
 * Give a scene the constraints a document holds, once it has the items they pose.
 *
 * @return the constraints as the document holds them
 * @throws std::logic_error when the scene refuses them, which loadConstraints() rules out
 **/
store::Scene::SavedConstraints giveConstraints(const scene::constraint::List& constraints, scene::Scene* scene);

/**
 * Write each constraint that is new, or that differs from the one saved or has another place, and
 * delete each saved one the scene no longer holds.
 *
 * @param saved the constraints as the document holds them, which are none for a whole write
 * @param after the constraints as the document will hold them once this commits
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> storeConstraints(v3d::database::Database* database, const scene::Scene& scene,
    const store::Scene::SavedConstraints& saved, store::Scene::SavedConstraints* after, store::Scene::Written* written);

};  // namespace v3d::editor::store::internal
