/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Migrations.h"

#include <api/database/Database.h>
#include <vertical3d/src/store/Scene.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

namespace v3d::editor::store::internal {

namespace {

/**
 * What takes a document's tables from version 1 to version 2: the parent column, which
 * version 1 does not have.
 **/
const char* const MIGRATE_FROM_1 =
"ALTER TABLE items ADD COLUMN parent INTEGER REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED;";

/**
 * What takes a document's tables from version 2 to version 3: the curves table.
 **/
const char* const MIGRATE_FROM_2 =
"CREATE TABLE curves ("
"  owner INTEGER NOT NULL REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED,"
"  property TEXT NOT NULL,"
"  type_version INTEGER NOT NULL,"
"  count INTEGER NOT NULL CHECK (count >= 0),"
"  keys BLOB NOT NULL,"
"  PRIMARY KEY (owner, property)) STRICT;";

/**
 * What takes a document's tables from version 3 to version 4: the name column.
 **/
const char* const MIGRATE_FROM_3 = "ALTER TABLE items ADD COLUMN name TEXT NOT NULL DEFAULT '';";

/**
 * What takes a document's tables from version 4 to version 5: where each item is shown, in the
 * views and in renders. An item from an older document is shown in both.
 **/
const char* const MIGRATE_FROM_4 =
"ALTER TABLE items ADD COLUMN views INTEGER NOT NULL DEFAULT 1 CHECK (views IN (0, 1));"
"ALTER TABLE items ADD COLUMN renders INTEGER NOT NULL DEFAULT 1 CHECK (renders IN (0, 1));";

/**
 * What takes a document's tables from version 5 to version 6: the geometry a mesh refers to, and
 * its blobs. A mesh from an older document keeps its geometry in its own row until it is written
 * again.
 **/
const char* const MIGRATE_FROM_5 =
"CREATE TABLE geometry ("
"  id INTEGER PRIMARY KEY,"
"  type_version INTEGER NOT NULL) STRICT;"
"CREATE TABLE geometry_buffers ("
"  geometry INTEGER NOT NULL REFERENCES geometry(id) ON DELETE CASCADE,"
"  role TEXT NOT NULL,"
"  count INTEGER NOT NULL CHECK (count >= 0),"
"  data BLOB NOT NULL,"
"  PRIMARY KEY (geometry, role)) STRICT;";

/**
 * What takes a document's tables from version 6 to version 7: the materials table.
 **/
const char* const MIGRATE_FROM_6 =
"CREATE TABLE materials ("
"  id TEXT PRIMARY KEY NOT NULL,"
"  name TEXT NOT NULL,"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;";

/**
 * What takes a document's tables from version 7 to version 8: the deformers table.
 **/
const char* const MIGRATE_FROM_7 =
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
 * What takes a document's tables from version 8 to version 9: the image files and their parts, and
 * the slots, attachments and skins of a figure.
 **/
const char* const MIGRATE_FROM_8 =
"CREATE TABLE images ("
"  id TEXT PRIMARY KEY NOT NULL,"
"  name TEXT NOT NULL,"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;"
"CREATE TABLE image_parts ("
"  image TEXT NOT NULL REFERENCES images(id) ON DELETE CASCADE,"
"  id INTEGER NOT NULL,"
"  position INTEGER NOT NULL,"
"  name TEXT NOT NULL,"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload)),"
"  PRIMARY KEY (image, id)) STRICT;"
"CREATE TABLE slots ("
"  figure INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
"  id INTEGER NOT NULL,"
"  position INTEGER NOT NULL,"
"  name TEXT NOT NULL,"
"  joint INTEGER NOT NULL REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED,"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload)),"
"  PRIMARY KEY (figure, id)) STRICT;"
"CREATE TABLE attachments ("
"  figure INTEGER NOT NULL,"
"  id INTEGER NOT NULL,"
"  position INTEGER NOT NULL,"
"  name TEXT NOT NULL,"
"  slot INTEGER NOT NULL,"
"  kind TEXT NOT NULL,"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload)),"
"  PRIMARY KEY (figure, id),"
"  FOREIGN KEY (figure, slot) REFERENCES slots(figure, id) ON DELETE CASCADE) STRICT;"
"CREATE TABLE skins ("
"  figure INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
"  id INTEGER NOT NULL,"
"  position INTEGER NOT NULL,"
"  name TEXT NOT NULL,"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload)),"
"  PRIMARY KEY (figure, id)) STRICT;";

/**
 * What takes a document's tables from version 9 to version 10: the table of the deformers' blobs.
 **/
constexpr const char* MIGRATE_FROM_9 =
"CREATE TABLE deformer_buffers ("
"  deformer INTEGER NOT NULL REFERENCES deformers(id) ON DELETE CASCADE,"
"  role TEXT NOT NULL,"
"  count INTEGER NOT NULL CHECK (count >= 0),"
"  data BLOB NOT NULL,"
"  PRIMARY KEY (deformer, role)) STRICT;";

/**
 * What takes a document's tables from version 10 to version 11: the table of constraints.
 **/
constexpr const char* MIGRATE_FROM_10 =
"CREATE TABLE constraints ("
"  id INTEGER PRIMARY KEY,"
"  position INTEGER NOT NULL,"
"  name TEXT NOT NULL,"
"  kind TEXT NOT NULL,"
"  enabled INTEGER NOT NULL CHECK (enabled IN (0, 1)),"
"  type_version INTEGER NOT NULL,"
"  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;";

};  // namespace

/**
 **/
bool migrate(v3d::database::Database* database, std::int32_t version) {
    if (version >= Scene::SCHEMA_VERSION) {
        return true;
    }
    // the step from each version is at the version less one
    const std::array steps{ MIGRATE_FROM_1, MIGRATE_FROM_2, MIGRATE_FROM_3, MIGRATE_FROM_4, MIGRATE_FROM_5, MIGRATE_FROM_6, MIGRATE_FROM_7,
        MIGRATE_FROM_8, MIGRATE_FROM_9, MIGRATE_FROM_10 };
    static_assert(std::tuple_size_v<decltype(steps)> == Scene::SCHEMA_VERSION - 1);
    return std::ranges::all_of(std::span(steps).subspan(static_cast<std::size_t>(version) - 1),
        [database](const char* step) { return database->execute(step); }) && database->userVersion(Scene::SCHEMA_VERSION);
}

};  // namespace v3d::editor::store::internal
