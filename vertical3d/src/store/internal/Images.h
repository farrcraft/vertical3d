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
 * The version of an image file's payload, which its row stores beside it.
 **/
inline constexpr std::int64_t IMAGE_VERSION = 1;

/**
 * The version of an image part's payload. One of version 1 names no layer, and is not one.
 **/
inline constexpr std::int64_t PART_VERSION = 2;

/**
 * Every image file a document holds, with its parts, once its next id is read. A document from
 * before image files holds none.
 *
 * @param version the version of the document's tables
 * @return nothing, or a failure that names the image file that cannot be read
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> loadImages(v3d::database::Database* database, std::int32_t version, Loaded* loaded);

/**
 * Write each image file that is new or differs from the one saved, and delete each saved one the
 * scene no longer holds.
 *
 * @param saved the image files as the document holds them, which are none for a whole write
 * @param after the image files as the document will hold them once this commits
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> storeImages(v3d::database::Database* database, const scene::Scene& scene,
    const store::Scene::SavedImages& saved, store::Scene::SavedImages* after, store::Scene::Written* written);

};  // namespace v3d::editor::store::internal
