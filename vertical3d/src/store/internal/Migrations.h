/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Database.h>

#include <cstdint>

namespace v3d::editor::store::internal {

/**
 * Take a document's tables forward to Scene::SCHEMA_VERSION, one version at a time.
 * @param version the version the tables are at, from 1
 * @return whether every step ran. The database's error says why one did not
 **/
bool migrate(v3d::database::Database* database, std::int32_t version);

};  // namespace v3d::editor::store::internal
