/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Database.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Kinds.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/internal/Inserts.h>
#include <vertical3d/src/store/internal/Loaded.h>

#include <cstdint>
#include <expected>

namespace v3d::editor::store::internal {

/**
 * What takes a document's tables from version 7 to version 8: the deformers table.
 **/
inline constexpr const char* MIGRATE_FROM_7 =
"CREATE TABLE deformers ("
"  id INTEGER PRIMARY KEY,"
"  item INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
"  position INTEGER NOT NULL,"
"  name TEXT NOT NULL,"
"  kind TEXT NOT NULL,"
"  enabled INTEGER NOT NULL CHECK (enabled IN (0, 1)),"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;";

/**
 * Give each mesh item a document holds its deformers, once its items and its next id are read. A
 * document from before deformers holds none.
 *
 * @param version the version of the document's tables
 * @param kinds the kinds of deformer there are, which every one the document holds is of
 * @return nothing, or a failure that names the deformer that cannot be read
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> loadDeformers(v3d::database::Database* database, std::int32_t version,
    const scene::deform::Kinds& kinds, Loaded* loaded);

/**
 * Write the deformers of an item, whose row is written and holds none. An item that is not a mesh
 * has none to write.
 *
 * @return whether each row was written
 **/
bool storeDeformers(Inserts* inserts, const scene::item::Item& item);

};  // namespace v3d::editor::store::internal
