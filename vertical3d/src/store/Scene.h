/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/log/Logger.h>
#include <api/material/Id.h>
#include <api/material/Material.h>
#include <api/animation/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <utility>

#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>

namespace v3d::editor::store {

/**
 * A scene document on disk: a SQLite database that holds one scene.
 *
 * Every item is a row of typed columns for what all items share, with a JSON payload for what
 * its kind adds. What all items share includes the item's parent, as a reference to the
 * parent's row, which is empty for an item with no parent, and where the item is shown. A
 * kind's Codec writes and reads its payload, and any blobs it adds in a table of its own, as a
 * curve item's curves are.
 *
 * A mesh's geometry is a record of its own, with its topology in blobs, and each mesh item's
 * payload refers to one by id. Mesh items that share a BRep refer to one record, and read back
 * sharing one BRep. The payload of a figure's mesh attachment refers to one in the same way. A
 * geometry nothing refers to is not written. The geometry's record names its
 * material slots and its weight groups, and each mesh item's payload refers to the material of each
 * slot by its id.
 *
 * The database's header carries APPLICATION_ID, so a database another program wrote is
 * refused, and SCHEMA_VERSION, the version of its tables. Each kind's codec has a version of
 * its own as well, stored in its row. A read refuses any of them that is newer than this build.
 *
 * Each curve is a row of its own, which names its owner's row and the property it drives, with
 * its keys in a blob. The document's timeline, render settings and unit of length are in its meta
 * table, and a document that names no unit measures in metres.
 *
 * Each deformer of a mesh item is a row of its own, which names the item, its kind and its place in
 * the item's stack. The rows of an item are written and deleted with the item's own. A read refuses
 * a kind the scene does not have.
 *
 * Each constraint is a row of its own, which names its kind and its place in the order, with a JSON
 * payload of its numbers, the items it poses, its target and its pole. A target or a pole can be an
 * item the document no longer holds. A read refuses a constraint that breaks one of
 * scene::constraint::Rules.
 *
 * Each material is a row of its own, by its id's text, with its name and a JSON payload that
 * MaterialCodec writes. A material no item uses is written as any other is. Each image file is a
 * row by its id's text as well, with a row for each of its parts.
 *
 * Each slot, attachment and skin of a figure is a row of its own, which names the figure. A slot's
 * place among them is its place in the draw order. They are written and deleted with the figure's
 * own row. A read refuses a figure whose records do not agree, or that refer to a joint outside it
 * or to an image the document does not hold.
 *
 * **A save writes only what changed.** The store remembers each item it last wrote or read, with
 * its revision, its place in the order and its parent, for the one document it last wrote or read.
 * A write to that document writes the rows of the items that are new or whose revision has moved.
 * It moves the rows of items whose place or parent alone changed, and deletes the rows of items
 * the scene no longer holds. It writes a geometry that is new or has changed, and deletes one no
 * item refers to any more. It writes a material or a constraint that is new or has changed, and
 * deletes one the scene no longer holds. A write to any other path, or to that path once the store
 * has failed to write it, writes the whole scene.
 **/
class Scene final {
 public:
    /**
     * "V3DS" in the database header's application id.
     **/
    static constexpr std::int32_t APPLICATION_ID = 0x56334453;

    /**
     * The version of the tables. An older one is migrated forward one version at a time,
     * by the first write to it. A read takes it as it is.
     *
     * Version 1 has no parent column, so every item it holds has no parent. Versions 1 and 2
     * have no curves table, so nothing they hold is animated. Versions 1 to 3 have no name
     * column, so every item they hold has an empty name. Versions 1 to 4 have no views or
     * renders column, so every item they hold is shown in both. Versions 1 to 5 have no
     * geometry tables, so each mesh they hold keeps its geometry in its own row. Versions 1 to 6
     * have no materials table, so they hold no material. Versions 1 to 7 have no deformers table,
     * so no mesh they hold is deformed. Versions 1 to 8 have no images, slots, attachments or skins
     * table, so they hold no figure. Versions 1 to 9 have no deformer_buffers table, so no mesh
     * they hold is bound to another. Versions 1 to 10 have no constraints table, so they hold no
     * constraint.
     **/
    static constexpr std::int32_t SCHEMA_VERSION = 11;

    /**
     * The version of a curve's keys, which a curve's row stores beside them.
     **/
    static constexpr std::int64_t CURVE_VERSION = 1;

    /**
     * The version of a deformer's payload, which a deformer's row stores beside it. A deformer of
     * version 1 does not say what it follows, so a skin of that version follows no joint.
     **/
    static constexpr std::int64_t DEFORMER_VERSION = 2;

    /**
     * The version of a constraint's payload, which a constraint's row stores beside it.
     **/
    static constexpr std::int64_t CONSTRAINT_VERSION = 1;

    /**
     * The version of a geometry's blobs, which a geometry's row stores beside them.
     **/
    static constexpr std::int64_t GEOMETRY_VERSION = 4;

    /**
     * What the last write did.
     **/
    struct Written {
        /** Whether it wrote the whole scene rather than its changes. **/
        bool whole = false;
        /** How many items' rows it wrote. **/
        std::size_t rows = 0;
        /** How many rows it gave a new place in the order or a new parent, and nothing else. **/
        std::size_t moved = 0;
        /** How many rows it deleted. **/
        std::size_t removed = 0;
        /** How many curves' rows it wrote or deleted. **/
        std::size_t curves = 0;
        /** How many geometries' rows it wrote or deleted. **/
        std::size_t geometries = 0;
        /** How many materials' rows it wrote or deleted. **/
        std::size_t materials = 0;
        /** How many image files it wrote or deleted, each with its parts. **/
        std::size_t images = 0;
        /** How many constraints' rows it wrote or deleted. **/
        std::size_t constraints = 0;
    };

    explicit Scene(const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * Replace the scene with what a document holds.
     *
     * The scene is left untouched unless the whole document is understood, so a failed open
     * does not also lose the scene in memory. Items come back in their saved order, with their
     * document ids, their parents and their curves, and with nothing selected. The scene takes
     * the document's timeline, and is posed at its frame. A document whose parents do not form a
     * set of trees is not understood.
     *
     * @return nothing, or why the document cannot be read, which names it
     * @throws std::invalid_argument for a null scene
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> read(const std::string& path, scene::Scene* scene);

    /**
     * Write the scene into a document, making the document when there is none. Only what
     * changed is written to the document this store last wrote or read, and the whole scene to
     * any other.
     *
     * Everything is written in one transaction, so a write that fails leaves the document as
     * it was. A document this build could not read is refused rather than overwritten.
     *
     * @return nothing, or why the scene was not written, which names the document
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> write(const std::string& path, const scene::Scene& scene);

    /**
     * @return what the last write that succeeded did
     **/
    const Written& written() const noexcept;

    /**
     * An item as the document holds it: the item, its revision, its place in the order, and
     * its parent's document id, which is 0 for none.
     **/
    struct Saved {
        boost::weak_ptr<scene::item::Item> item;
        std::uint64_t revision = 0;
        std::int64_t position = 0;
        std::int64_t parent = 0;
    };

    /**
     * The curves as the document holds them, by their owner's document id and their property.
     **/
    using SavedCurves = std::map<std::pair<std::int64_t, std::string>, v3d::animation::Curve>;

    /**
     * A geometry as the document holds it: the BRep, how many changes it had counted, and
     * whether its row is at GEOMETRY_VERSION. A row at an earlier version is written again.
     **/
    struct SavedGeometry {
        boost::weak_ptr<v3d::brep::BRep> geometry;
        std::uint64_t changes = 0;
        bool current = true;
    };

    /**
     * The geometries as the document holds them, by their id.
     **/
    using SavedGeometries = std::map<std::int64_t, SavedGeometry>;

    /**
     * The materials as the document holds them, by their id.
     **/
    using SavedMaterials = std::map<v3d::material::Id, boost::shared_ptr<const v3d::material::Material>>;

    /**
     * The image files as the document holds them, by their id.
     **/
    using SavedImages = std::map<v3d::material::Id, boost::shared_ptr<const scene::image::File>>;

    /**
     * A constraint as the document holds it, and its place in the order.
     **/
    struct SavedConstraint {
        scene::constraint::Constraint constraint;
        std::int64_t position = 0;

        bool operator==(const SavedConstraint& other) const = default;
    };

    /**
     * The constraints as the document holds them, by their id.
     **/
    using SavedConstraints = std::map<std::int64_t, SavedConstraint>;

 private:
    /**
     * The tables of a scene document at SCHEMA_VERSION.
     *
     * An item's kind is not checked by the table, so a new kind needs no new schema. Its payload
     * must be JSON. A buffer belongs to one item and goes when the item does. A geometry's buffer
     * belongs to one geometry in the same way, and a deformer's to one deformer. A parent is
     * checked when a write commits rather than row by row, because a changed row is deleted and
     * written again while its children still name it. A mesh's payload names its geometry, and a
     * constraint's the items it poses and reads, which no table can check.
     **/
    static constexpr const char* SCHEMA =
        "CREATE TABLE meta ("
        "  key TEXT PRIMARY KEY NOT NULL,"
        "  value ANY NOT NULL) STRICT;"
        "CREATE TABLE items ("
        "  id INTEGER PRIMARY KEY,"
        "  position INTEGER NOT NULL,"
        "  kind TEXT NOT NULL,"
        "  type_version INTEGER NOT NULL,"
        "  tx REAL NOT NULL, ty REAL NOT NULL, tz REAL NOT NULL,"
        "  rx REAL NOT NULL, ry REAL NOT NULL, rz REAL NOT NULL, rw REAL NOT NULL,"
        "  sx REAL NOT NULL, sy REAL NOT NULL, sz REAL NOT NULL,"
        "  payload TEXT NOT NULL CHECK (json_valid(payload)),"
        "  parent INTEGER REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED,"
        "  name TEXT NOT NULL DEFAULT '',"
        "  views INTEGER NOT NULL DEFAULT 1 CHECK (views IN (0, 1)),"
        "  renders INTEGER NOT NULL DEFAULT 1 CHECK (renders IN (0, 1))) STRICT;"
        "CREATE TABLE buffers ("
        "  item INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
        "  role TEXT NOT NULL,"
        "  count INTEGER NOT NULL CHECK (count >= 0),"
        "  data BLOB NOT NULL,"
        "  PRIMARY KEY (item, role)) STRICT;"
        "CREATE TABLE curves ("
        "  owner INTEGER NOT NULL REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED,"
        "  property TEXT NOT NULL,"
        "  type_version INTEGER NOT NULL,"
        "  count INTEGER NOT NULL CHECK (count >= 0),"
        "  keys BLOB NOT NULL,"
        "  PRIMARY KEY (owner, property)) STRICT;"
        "CREATE TABLE geometry ("
        "  id INTEGER PRIMARY KEY,"
        "  type_version INTEGER NOT NULL) STRICT;"
        "CREATE TABLE geometry_buffers ("
        "  geometry INTEGER NOT NULL REFERENCES geometry(id) ON DELETE CASCADE,"
        "  role TEXT NOT NULL,"
        "  count INTEGER NOT NULL CHECK (count >= 0),"
        "  data BLOB NOT NULL,"
        "  PRIMARY KEY (geometry, role)) STRICT;"
        "CREATE TABLE materials ("
        "  id TEXT PRIMARY KEY NOT NULL,"
        "  name TEXT NOT NULL,"
        "  type_version INTEGER NOT NULL,"
        "  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;"
        "CREATE TABLE deformers ("
        "  id INTEGER PRIMARY KEY,"
        "  item INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
        "  position INTEGER NOT NULL,"
        "  name TEXT NOT NULL,"
        "  kind TEXT NOT NULL,"
        "  enabled INTEGER NOT NULL CHECK (enabled IN (0, 1)),"
        "  type_version INTEGER NOT NULL,"
        "  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;"
        "CREATE TABLE deformer_buffers ("
        "  deformer INTEGER NOT NULL REFERENCES deformers(id) ON DELETE CASCADE,"
        "  role TEXT NOT NULL,"
        "  count INTEGER NOT NULL CHECK (count >= 0),"
        "  data BLOB NOT NULL,"
        "  PRIMARY KEY (deformer, role)) STRICT;"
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
        "  PRIMARY KEY (figure, id)) STRICT;"
        "CREATE TABLE constraints ("
        "  id INTEGER PRIMARY KEY,"
        "  position INTEGER NOT NULL,"
        "  name TEXT NOT NULL,"
        "  kind TEXT NOT NULL,"
        "  enabled INTEGER NOT NULL CHECK (enabled IN (0, 1)),"
        "  type_version INTEGER NOT NULL,"
        "  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;";

    /**
     * Remember no document, so the next write to any path writes the whole scene.
     **/
    void forget();

    boost::shared_ptr<v3d::log::Logger> logger_;
    // the document this store last wrote or read, and its items by document id
    std::string path_;
    std::map<std::int64_t, Saved> saved_;
    SavedCurves curves_;
    SavedGeometries geometries_;
    SavedMaterials materials_;
    SavedImages images_;
    SavedConstraints constraints_;
    Written written_;
};

};  // namespace v3d::editor::store
