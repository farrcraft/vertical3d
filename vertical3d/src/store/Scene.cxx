/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scene.h"

#include <api/database/Binder.h>
#include <api/database/Columns.h>
#include <api/database/Database.h>
#include <api/database/Statement.h>
#include <api/database/Transaction.h>
#include <api/brep/BRep.h>
#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/animation/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/src/store/codec/Codec.h>
#include <vertical3d/src/store/codec/MeshCodec.h>
#include <vertical3d/src/store/internal/Deformers.h>
#include <vertical3d/src/store/internal/Inserts.h>
#include <vertical3d/src/store/internal/Loaded.h>
#include <vertical3d/src/store/internal/Materials.h>
#include <vertical3d/src/store/internal/Writes.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "Blob.h"
#include "Buffer.h"
#include "Bytes.h"
#include "Cursor.h"
#include "Payload.h"
#include "Records.h"

#include <boost/filesystem.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store {

namespace {

// blobs are written as the machine holds them, which is the order the format defines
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
 * The first version of the tables that holds geometry as a record of its own.
 **/
constexpr std::int32_t GEOMETRY_TABLES = 6;

/**
 * The size of one key of a curve: its frame, value, in slope and out slope, then its
 * interpolation and whether it is automatic, a byte each, and two bytes of padding.
 **/
constexpr std::size_t KEY_SIZE = (4 * sizeof(float)) + 4;

using v3d::database::Binder;
using v3d::database::Columns;

/**
 * Read the next three columns of a row as a vector.
 **/
glm::vec3 vector(Columns* row) {
    const auto x = static_cast<float>(row->real());
    const auto y = static_cast<float>(row->real());
    const auto z = static_cast<float>(row->real());
    return glm::vec3(x, y, z);
}

/**
 * A reference to an item's row, which is NULL for 0.
 **/
std::optional<std::int64_t> reference(std::int64_t id) {
    return id == 0 ? std::nullopt : std::optional<std::int64_t>(id);
}

/**
 * Whether this build reads a row at a version: one from 1 to the version it writes. A version
 * below 1 is not one any build wrote.
 **/
std::expected<void, v3d::type::Failure> current(const std::string& kind, std::int64_t version, std::int64_t latest) {
    if (version > latest) {
        return v3d::type::fail("its " + kind + " was written by a later build");
    }
    if (version < 1) {
        return v3d::type::fail("its " + kind + " has no version this build can read");
    }
    return {};
}

/**
 * Check a document's header against this build.
 *
 * @param fresh set when the database is empty and has no header at all, so it can be made
 *        into a document. Null when that is not allowed
 * @param version set to the version of the document's tables
 **/
std::expected<void, v3d::type::Failure> header(v3d::database::Database* database, bool* fresh, std::int32_t* version) {
    std::int32_t application = 0;
    if (!database->applicationId(&application) || !database->userVersion(version)) {
        return v3d::type::fail(database->error());
    }
    if (application == 0 && *version == 0 && fresh != nullptr) {
        v3d::database::Statement tables = database->prepare("SELECT count(*) FROM sqlite_schema");
        if (tables.step() == v3d::database::Statement::Step::Row && tables.integer(0) == 0) {
            *fresh = true;
            return {};
        }
    }
    if (application != Scene::APPLICATION_ID) {
        return v3d::type::fail("it is not a scene document");
    }
    if (*version > Scene::SCHEMA_VERSION) {
        return v3d::type::fail("it was written by a later build");
    }
    if (*version < 1) {
        return v3d::type::fail("it has no schema version this build can read");
    }
    return {};
}

/**
 * Take a document's tables forward to SCHEMA_VERSION, one version at a time.
 * @param version the version the tables are at, from 1
 **/
bool migrate(v3d::database::Database* database, std::int32_t version) {
    if (version >= Scene::SCHEMA_VERSION) {
        return true;
    }
    // the step from each version is at the version less one
    const std::array steps{ MIGRATE_FROM_1, MIGRATE_FROM_2, MIGRATE_FROM_3, MIGRATE_FROM_4, MIGRATE_FROM_5, MIGRATE_FROM_6, internal::MIGRATE_FROM_7 };
    static_assert(std::tuple_size_v<decltype(steps)> == Scene::SCHEMA_VERSION - 1);
    return std::ranges::all_of(std::span(steps).subspan(static_cast<std::size_t>(version) - 1),
        [database](const char* step) { return database->execute(step); }) && database->userVersion(Scene::SCHEMA_VERSION);
}

/**
 * The item one row of the items table describes, without its id or its placement. The blobs
 * it read are added to read, and its id to loaded's older ones when its kind's version is
 * earlier than this build writes.
 **/
codec::Decoded readKind(std::int64_t id, const std::string& kind, std::int64_t version, const boost::json::object& payload,
    v3d::database::Statement* buffers, std::size_t* read, internal::Loaded* loaded) {
    const codec::Codec* reader = codec::codecNamed(kind);
    if (reader == nullptr) {
        return v3d::type::fail("its kind, " + kind + ", is not one this build reads");
    }
    if (auto known = current(kind, version, reader->version()); !known) {
        return std::unexpected(std::move(known.error()));
    }
    if (version < reader->version()) {
        loaded->older.insert(id);
    }
    // from version 2 every kind's payload holds the rotation order, and an item from before it
    // turns in the order a new item takes
    boost::json::object fields = payload;
    std::optional<scene::item::Item::Order> order = scene::item::Item::Order::XYZ;
    if (version >= 2) {
        auto* const found = fields.find("order");
        if (found == fields.end()) {
            return v3d::type::fail("its payload has no order");
        }
        order = scene::item::orderNamed(word(found->value()));
        if (!order) {
            return v3d::type::fail("its order is not one of the six");
        }
        fields.erase(found);
    }
    codec::Blobs blobs;
    if (reader->buffered()) {
        if (!buffers->reset() || !buffers->bindInteger(1, id)) {
            return v3d::type::fail(buffers->error());
        }
        while (buffers->step() == v3d::database::Statement::Step::Row) {
            Columns row(*buffers);
            const std::string role = row.text();
            const std::int64_t count = row.integer();
            const std::span<const std::byte> data = row.blob();
            blobs[role] = Blob{ .count = count, .data = std::vector<std::byte>(data.begin(), data.end()) };
        }
    }
    *read += blobs.size();
    codec::Decoded decoded = reader->read(version, fields, blobs, loaded->records);
    if (decoded) {
        (*decoded)->order(*order);
    }
    return decoded;
}

/**
 * The item a row of the items table describes, whole.
 **/
codec::Decoded readItem(const v3d::database::Statement& rows, v3d::database::Statement* buffers, std::int64_t* parent,
    std::size_t* read, internal::Loaded* loaded) {
    Columns row(rows);
    const std::int64_t id = row.integer();
    const std::string kind = row.text();
    const std::int64_t version = row.integer();
    const glm::vec3 translation = vector(&row);
    const glm::vec3 axis = vector(&row);
    const auto w = static_cast<float>(row.real());
    const glm::vec3 scale = vector(&row);
    const std::string text = row.text();
    *parent = row.integer();
    const std::string name = row.text();
    const std::int64_t views = row.integer();
    const std::int64_t renders = row.integer();

    if (id <= 0 || *parent < 0 || !finite(translation) || !finite(axis) || !std::isfinite(w) || !finite(scale)) {
        return v3d::type::fail("its id or its placement is not valid");
    }
    boost::system::error_code error;
    const boost::json::value parsed = boost::json::parse(text, error);
    if (error || !parsed.is_object()) {
        return v3d::type::fail("its payload is not an object");
    }
    codec::Decoded decoded = readKind(id, kind, version, parsed.as_object(), buffers, read, loaded);
    if (!decoded) {
        return decoded;
    }
    const boost::shared_ptr<scene::item::Item>& item = *decoded;
    item->documentId(id);
    item->name(name);
    item->shown({ .views = views != 0, .renders = renders != 0 });
    item->translation(translation);
    item->rotation(glm::quat(w, axis.x, axis.y, axis.z));
    item->scale(scale);
    return decoded;
}

/**
 * Whether every parent is an item the document holds, and no item is its own ancestor.
 **/
bool trees(const internal::Loaded& loaded) {
    std::map<std::int64_t, bool> held;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        held[item->documentId()] = true;
    }
    for (const auto& [child, parent] : loaded.parents) {
        if (!held.contains(parent)) {
            return false;
        }
        // a walk up from an item that takes more steps than there are items has gone round
        std::size_t steps = 0;
        for (auto above = loaded.parents.find(child); above != loaded.parents.end();
            above = loaded.parents.find(above->second)) {
            if (++steps > loaded.items.size()) {
                return false;
            }
        }
    }
    return true;
}

/**
 * Every geometry a document holds, into loaded's records. A document from before geometry was a
 * record of its own holds none.
 **/
std::expected<void, v3d::type::Failure> loadGeometry(v3d::database::Database* database, std::int32_t version, internal::Loaded* loaded) {
    if (version < GEOMETRY_TABLES) {
        return {};
    }
    v3d::database::Statement rows = database->prepare("SELECT id, type_version FROM geometry ORDER BY id");
    v3d::database::Statement buffers = database->prepare("SELECT role, count, data FROM geometry_buffers WHERE geometry = ?1");
    if (!rows.valid() || !buffers.valid()) {
        return v3d::type::fail(database->error());
    }
    std::size_t read = 0;
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        const std::int64_t id = rows.integer(0);
        const auto failed = [id](const std::string& reason) {
            return v3d::type::fail("geometry " + std::to_string(id) + ": " + reason);
        };
        const std::int64_t geometryVersion = rows.integer(1);
        if (auto known = current("geometry", geometryVersion, Scene::GEOMETRY_VERSION); !known) {
            return failed(known.error().reason);
        }
        if (geometryVersion < Scene::GEOMETRY_VERSION) {
            loaded->olderGeometry.insert(id);
        }
        if (!buffers.reset() || !buffers.bindInteger(1, id)) {
            return v3d::type::fail(buffers.error());
        }
        codec::Blobs blobs;
        while (buffers.step() == v3d::database::Statement::Step::Row) {
            Columns row(buffers);
            const std::string role = row.text();
            const std::int64_t count = row.integer();
            const std::span<const std::byte> data = row.blob();
            blobs[role] = Blob{ .count = count, .data = std::vector<std::byte>(data.begin(), data.end()) };
        }
        read += blobs.size();
        const boost::shared_ptr<v3d::brep::BRep> geometry = boost::make_shared<v3d::brep::BRep>();
        if (auto decoded = codec::MeshCodec::decode(geometryVersion, blobs, geometry.get()); !decoded) {
            return failed(decoded.error().reason);
        }
        loaded->records.geometry(id, geometry);
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(rows.error());
    }
    // a blob no geometry read is data this build does not read
    v3d::database::Statement count = database->prepare("SELECT count(*) FROM geometry_buffers");
    if (count.step() != v3d::database::Statement::Step::Row || static_cast<std::size_t>(count.integer(0)) != read) {
        return v3d::type::fail("it holds blobs that belong to no geometry");
    }
    return {};
}

/**
 * Whether every geometry the document holds is one a mesh item refers to.
 **/
bool referred(const internal::Loaded& loaded) {
    std::set<const v3d::brep::BRep*> shown;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (mesh && loaded.records.idOf(*mesh->geometry()) != 0) {
            shown.insert(mesh->geometry().get());
        }
    }
    return shown.size() == loaded.records.geometries();
}

/**
 * Every item a document holds, with its parent, and the next id.
 **/
std::expected<void, v3d::type::Failure> load(v3d::database::Database* database, std::int32_t version, internal::Loaded* loaded) {
    // a document from before items had parents has none to read
    const std::string parent = version >= 2 ? "parent" : "NULL";
    // nor one from before items had names
    const std::string name = version >= 4 ? "name" : "''";
    // and an item from before items could be hidden is shown everywhere
    const std::string shown = version >= 5 ? "views, renders" : "1, 1";
    v3d::database::Statement rows = database->prepare(
        "SELECT id, kind, type_version, tx, ty, tz, rx, ry, rz, rw, sx, sy, sz, payload, " + parent + ", " + name + ", " +
        shown + " FROM items ORDER BY position, id");
    v3d::database::Statement buffers = database->prepare("SELECT role, count, data FROM buffers WHERE item = ?1");
    if (!rows.valid() || !buffers.valid()) {
        return v3d::type::fail(database->error());
    }

    std::int64_t highest = 0;
    std::size_t blobs = 0;
    v3d::database::Statement::Step step = rows.step();
    for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
        std::int64_t above = 0;
        const codec::Decoded decoded = readItem(rows, &buffers, &above, &blobs, loaded);
        if (!decoded) {
            return v3d::type::fail("item " + std::to_string(rows.integer(0)) + ": " + decoded.error().reason);
        }
        const boost::shared_ptr<scene::item::Item>& item = *decoded;
        loaded->items.push_back(item);
        if (above != 0) {
            loaded->parents[item->documentId()] = above;
        }
        highest = std::max(highest, item->documentId());
    }
    if (step == v3d::database::Statement::Step::Failed) {
        return v3d::type::fail(rows.error());
    }
    if (!trees(*loaded)) {
        return v3d::type::fail("its parents do not form a set of trees");
    }
    if (!referred(*loaded)) {
        return v3d::type::fail("it holds geometry no mesh refers to");
    }

    // a blob no item's codec read is data this build does not read
    v3d::database::Statement count = database->prepare("SELECT count(*) FROM buffers");
    if (count.step() != v3d::database::Statement::Step::Row || static_cast<std::size_t>(count.integer(0)) != blobs) {
        return v3d::type::fail("it holds blobs that belong to no item");
    }

    v3d::database::Statement next = database->prepare("SELECT value FROM meta WHERE key = 'next_id'");
    if (next.step() != v3d::database::Statement::Step::Row || next.integer(0) <= highest) {
        return v3d::type::fail("its next id is missing or is not above every id it holds");
    }
    loaded->next = next.integer(0);
    return {};
}

/**
 * A curve's keys, from its blob.
 **/
std::expected<v3d::animation::Curve, v3d::type::Failure> decodeKeys(std::span<const std::byte> bytes, std::int64_t count) {
    if (count < 0 || static_cast<std::size_t>(count) * KEY_SIZE != bytes.size()) {
        return v3d::type::fail("its keys do not fill their blob exactly");
    }
    Cursor cursor(bytes);
    std::vector<v3d::animation::Curve::Key> keys;
    for (std::int64_t index = 0; index < count; index++) {
        v3d::animation::Curve::Key key;
        key.frame = cursor.next<float>();
        key.value = cursor.next<float>();
        key.in = cursor.next<float>();
        key.out = cursor.next<float>();
        const auto interpolation = cursor.next<std::uint8_t>();
        const auto automatic = cursor.next<std::uint8_t>();
        static_cast<void>(cursor.next<std::uint16_t>());
        if (interpolation > static_cast<std::uint8_t>(v3d::animation::Curve::Interpolation::Bezier) || automatic > 1) {
            return v3d::type::fail("a key's interpolation or its slopes are not ones this build reads");
        }
        key.interpolation = static_cast<v3d::animation::Curve::Interpolation>(interpolation);
        key.automatic = automatic == 1;
        keys.push_back(key);
    }
    return v3d::animation::Curve::validate(keys).transform([&keys]() { return v3d::animation::Curve(keys); });
}

/**
 * A curve's keys, as its blob.
 **/
std::vector<std::byte> encodeKeys(const v3d::animation::Curve& curve) {
    std::vector<std::byte> bytes;
    for (const v3d::animation::Curve::Key& key : curve.keys()) {
        put(&bytes, key.frame);
        put(&bytes, key.value);
        put(&bytes, key.in);
        put(&bytes, key.out);
        put(&bytes, static_cast<std::uint8_t>(key.interpolation));
        put(&bytes, static_cast<std::uint8_t>(key.automatic ? 1 : 0));
        put(&bytes, static_cast<std::uint16_t>(0));
    }
    return bytes;
}

/**
 * Every curve a document holds, once its items are read.
 **/
std::expected<void, v3d::type::Failure> loadAnimation(v3d::database::Database* database, std::int32_t version, internal::Loaded* loaded) {
    std::map<std::int64_t, boost::shared_ptr<const scene::item::Item>> owners;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded->items) {
        owners[item->documentId()] = item;
    }
    // a document from before curves has none to read
    if (version >= 3) {
        v3d::database::Statement rows = database->prepare(
            "SELECT owner, property, type_version, count, keys FROM curves ORDER BY owner, property");
        if (!rows.valid()) {
            return v3d::type::fail(database->error());
        }
        v3d::database::Statement::Step step = rows.step();
        for (; step == v3d::database::Statement::Step::Row; step = rows.step()) {
            Columns row(rows);
            internal::Loaded::Animated animated;
            animated.owner = row.integer();
            animated.path = row.text();
            const std::int64_t curveVersion = row.integer();
            const std::int64_t count = row.integer();
            const std::span<const std::byte> keys = row.blob();
            const auto owner = owners.find(animated.owner);
            std::expected<v3d::animation::Curve, v3d::type::Failure> curve = v3d::type::fail("it drives a property its owner does not have");
            if (owner != owners.end() && scene::declares(*owner->second, animated.path)) {
                curve = current("curve", curveVersion, Scene::CURVE_VERSION).and_then([&]() { return decodeKeys(keys, count); });
            }
            if (curve && curve->empty()) {
                curve = v3d::type::fail("it has no keys");
            }
            if (!curve) {
                return v3d::type::fail("the curve " + animated.path + " of item " + std::to_string(animated.owner) + ": " +
                    curve.error().reason);
            }
            animated.curve = *curve;
            loaded->curves.push_back(animated);
        }
        if (step == v3d::database::Statement::Step::Failed) {
            return v3d::type::fail(rows.error());
        }
    }

    return {};
}

/**
 * One row of the meta table that holds a part of the timeline, the render settings or the unit
 * of length.
 **/
std::expected<void, v3d::type::Failure> readSetting(const v3d::database::Statement& meta, internal::Loaded* loaded) {
    const std::string key = meta.text(0);
    if (key == "rate") {
        loaded->timeline.rate = static_cast<float>(meta.real(1));
    } else if (key == "start") {
        loaded->timeline.start = static_cast<int>(meta.integer(1));
    } else if (key == "end") {
        loaded->timeline.end = static_cast<int>(meta.integer(1));
    } else if (key == "frame") {
        loaded->timeline.frame = static_cast<int>(meta.integer(1));
    } else if (key == "auto_key") {
        loaded->timeline.autoKey = meta.integer(1) != 0;
    } else if (key == "length_unit") {
        const std::optional<scene::Length> unit = scene::lengthOf(meta.text(1));
        if (!unit) {
            return v3d::type::fail("its unit of length is one this build does not have");
        }
        loaded->length = *unit;
    } else if (key == "render_device") {
        const std::optional<scene::RenderSettings::Device> device = scene::deviceNamed(meta.text(1));
        if (!device) {
            return v3d::type::fail("its render device is one this build does not have");
        }
        loaded->render.device = *device;
    } else {
        // a negative or oversized number is held just out of range, so valid() refuses it
        const auto number = static_cast<unsigned int>(
            std::clamp<std::int64_t>(meta.integer(1), 0, scene::RenderSettings::LARGEST_SIDE + 1));
        if (key == "render_width") {
            loaded->render.size.x = number;
        } else if (key == "render_height") {
            loaded->render.size.y = number;
        } else {
            loaded->render.samples = number;
        }
    }
    return {};
}

/**
 * A document's timeline, render settings and unit of length, from its meta table. Each part a
 * document does not hold keeps its default, and a key this build does not read is passed over.
 **/
std::expected<void, v3d::type::Failure> loadSettings(v3d::database::Database* database, internal::Loaded* loaded) {
    v3d::database::Statement meta = database->prepare(
        "SELECT key, value FROM meta WHERE key IN ('rate', 'start', 'end', 'frame', 'auto_key', "
        "'render_width', 'render_height', 'render_samples', 'render_device', 'length_unit')");
    if (!meta.valid()) {
        return v3d::type::fail(database->error());
    }
    while (meta.step() == v3d::database::Statement::Step::Row) {
        if (auto read = readSetting(meta, loaded); !read) {
            return read;
        }
    }
    if (!loaded->timeline.valid()) {
        return v3d::type::fail("its timeline's rate, range or frame is not valid");
    }
    if (!loaded->render.valid()) {
        return v3d::type::fail("its render settings' size or samples are not valid");
    }
    return {};
}

/**
 * Write one item's row, and its blobs.
 **/
bool storeItem(internal::Inserts* inserts, const Records& records, const boost::shared_ptr<scene::item::Item>& item, std::int64_t position,
    std::int64_t parent) {
    const codec::Codec& writer = codec::codecOf(item->kind());
    boost::json::object fields = writer.payload(*item, records);
    fields["order"] = std::string(scene::item::name(item->order()));
    const std::string payload = boost::json::serialize(fields);
    const glm::vec3 translation = item->translation();
    const glm::quat rotation = item->rotation();
    const glm::vec3 scale = item->scale();
    if (!Binder(&inserts->item).integer(item->documentId()).integer(position).text(std::string(writer.name()))
        .integer(writer.version())
        .reals({ translation.x, translation.y, translation.z, rotation.x, rotation.y, rotation.z, rotation.w })
        .reals({ scale.x, scale.y, scale.z }).text(payload).integer(reference(parent)).text(item->name())
        .integer(item->shown().views ? 1 : 0).integer(item->shown().renders ? 1 : 0).run()) {
        return false;
    }
    return internal::storeDeformers(inserts, *item) && std::ranges::all_of(writer.buffers(*item), [&](const Buffer& buffer) {
        return Binder(&inserts->buffer).integer(item->documentId()).text(buffer.role)
            .integer(static_cast<std::int64_t>(buffer.count)).blob(buffer.data).run();
    });
}

/**
 * Write each geometry the scene's mesh items show that is new or has changed since the
 * geometries saved, and delete each saved one no item shows any more. A geometry the document
 * holds keeps its id, and a new one takes an id above every id saved.
 *
 * @param records set to every geometry the document will hold, by id
 * @param after the geometries as the document will hold them once this commits
 **/
bool storeGeometry(internal::Writes* writes, const scene::Scene& scene, const Scene::SavedGeometries& saved, Records* records,
    Scene::SavedGeometries* after, Scene::Written* written) {
    std::map<const v3d::brep::BRep*, std::int64_t> held;
    std::int64_t next = 1;
    for (const auto& [id, kept] : saved) {
        if (const boost::shared_ptr<v3d::brep::BRep> geometry = kept.geometry.lock()) {
            held[geometry.get()] = id;
        }
        next = std::max(next, id + 1);
    }
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (!mesh || records->idOf(*mesh->geometry()) != 0) {
            continue;
        }
        const boost::shared_ptr<v3d::brep::BRep>& geometry = mesh->geometry();
        const auto found = held.find(geometry.get());
        const bool known = found != held.end();
        const std::int64_t id = known ? found->second : next++;
        records->geometry(id, geometry);
        (*after)[id] = Scene::SavedGeometry{ .geometry = geometry, .changes = geometry->changes() };
        if (known && saved.at(id).current && saved.at(id).changes == geometry->changes()) {
            continue;
        }
        // a deleted geometry's row takes its blobs with it
        const bool ran = (!known || Binder(&writes->removeGeometry).integer(id).run()) &&
            Binder(&writes->inserts.geometry).integer(id).integer(Scene::GEOMETRY_VERSION).run() &&
            std::ranges::all_of(codec::MeshCodec::encode(*geometry), [&](const Buffer& buffer) {
                return Binder(&writes->inserts.geometryBuffer).integer(id).text(buffer.role)
                    .integer(static_cast<std::int64_t>(buffer.count)).blob(buffer.data).run();
            });
        if (!ran) {
            return false;
        }
        written->geometries++;
    }
    return std::ranges::all_of(saved, [&](const std::pair<const std::int64_t, Scene::SavedGeometry>& kept) {
        if (after->contains(kept.first)) {
            return true;
        }
        written->geometries++;
        return Binder(&writes->removeGeometry).integer(kept.first).run();
    });
}

/**
 * Write the scene's changes since the items saved, or every item when nothing is saved, the
 * geometry its mesh items show, and the next id. A deleted row takes its blobs with it.
 *
 * @param saved the items as the document holds them, which a whole write has emptied
 * @param after the items as the document will hold them once this commits
 **/
std::expected<void, v3d::type::Failure> store(v3d::database::Database* database, const scene::Scene& scene,
    const std::map<std::int64_t, Scene::Saved>& saved, std::map<std::int64_t, Scene::Saved>* after,
    const Scene::SavedGeometries& savedGeometry, Scene::SavedGeometries* afterGeometry, Scene::Written* written) {
    internal::Writes writes(database);
    if (!writes.valid()) {
        return v3d::type::fail(database->error());
    }
    Records records;
    for (const boost::shared_ptr<const v3d::material::Material>& material : scene.materials()) {
        records.material(material->id);
    }
    if (!storeGeometry(&writes, scene, savedGeometry, &records, afterGeometry, written)) {
        return v3d::type::fail(writes.error());
    }

    std::int64_t position = 0;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const std::int64_t id = item->documentId();
        const boost::shared_ptr<scene::item::Item> above = scene.parent(item->id());
        const std::int64_t parent = above ? above->documentId() : 0;
        const auto found = saved.find(id);
        const bool known = found != saved.end();
        bool ran = true;
        if (known && found->second.item.lock() == item && found->second.revision == item->revision()) {
            if (found->second.position != position || found->second.parent != parent) {
                ran = Binder(&writes.move).integer(position).integer(reference(parent)).integer(id).run();
                written->moved++;
            }
        } else {
            ran = (!known || Binder(&writes.remove).integer(id).run()) && storeItem(&writes.inserts, records, item, position, parent);
            written->rows++;
        }
        if (!ran) {
            return v3d::type::fail(writes.error());
        }
        (*after)[id] = Scene::Saved{ .item = item, .revision = item->revision(), .position = position, .parent = parent };
        position++;
    }

    for (const auto& [id, kept] : saved) {
        if (!after->contains(id)) {
            if (!Binder(&writes.remove).integer(id).run()) {
                return v3d::type::fail(writes.error());
            }
            written->removed++;
        }
    }

    if (!Binder(&writes.next).integer(scene.nextDocumentId()).run()) {
        return v3d::type::fail(writes.error());
    }
    return {};
}

/**
 * Write the curves that changed since the curves saved, or every curve when none is saved, and
 * the timeline. A curve no item has any more is deleted.
 *
 * @param after the curves as the document will hold them once this commits
 **/
std::expected<void, v3d::type::Failure> storeAnimation(v3d::database::Database* database, const scene::Scene& scene,
    const Scene::SavedCurves& saved, Scene::SavedCurves* after, Scene::Written* written) {
    v3d::database::Statement upsert = database->prepare(
        "INSERT OR REPLACE INTO curves (owner, property, type_version, count, keys) VALUES (?, ?, ?, ?, ?)");
    v3d::database::Statement drop = database->prepare("DELETE FROM curves WHERE owner = ? AND property = ?");
    v3d::database::Statement meta = database->prepare("INSERT OR REPLACE INTO meta (key, value) VALUES (?, ?)");
    if (!upsert.valid() || !drop.valid() || !meta.valid()) {
        return v3d::type::fail(database->error());
    }
    const auto failed = [](const v3d::database::Statement& statement) -> std::expected<void, v3d::type::Failure> {
        return v3d::type::fail(statement.error());
    };

    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        for (const auto& [path, curve] : scene.curves(item->id())) {
            const auto key = std::make_pair(item->documentId(), path);
            const auto found = saved.find(key);
            if (found == saved.end() || !(found->second == curve)) {
                if (!Binder(&upsert).integer(item->documentId()).text(path).integer(Scene::CURVE_VERSION)
                    .integer(static_cast<std::int64_t>(curve.keys().size())).blob(encodeKeys(curve)).run()) {
                    return failed(upsert);
                }
                written->curves++;
            }
            (*after)[key] = curve;
        }
    }
    for (const auto& [key, curve] : saved) {
        if (!after->contains(key)) {
            if (!Binder(&drop).integer(key.first).text(key.second).run()) {
                return failed(drop);
            }
            written->curves++;
        }
    }

    const scene::Timeline& timeline = scene.timeline();
    const scene::RenderSettings& render = scene.renderSettings();
    const bool wrote = Binder(&meta).text("rate").real(timeline.rate).run() &&
        Binder(&meta).text("start").integer(timeline.start).run() &&
        Binder(&meta).text("end").integer(timeline.end).run() &&
        Binder(&meta).text("frame").integer(timeline.frame).run() &&
        Binder(&meta).text("auto_key").integer(timeline.autoKey ? 1 : 0).run() &&
        Binder(&meta).text("render_width").integer(render.size.x).run() &&
        Binder(&meta).text("render_height").integer(render.size.y).run() &&
        Binder(&meta).text("render_samples").integer(render.samples).run() &&
        Binder(&meta).text("render_device").text(std::string(scene::deviceName(render.device))).run() &&
        Binder(&meta).text("length_unit").text(std::string(scene::symbol(scene.length()))).run();
    return wrote ? std::expected<void, v3d::type::Failure>() : failed(meta);
}

};  // namespace

/**
 **/
Scene::Scene(const boost::shared_ptr<v3d::log::Logger>& logger) :
    logger_(logger) {
}

/**
 **/
std::expected<void, v3d::type::Failure> Scene::read(const std::string& path, scene::Scene* scene) {
    if (scene == nullptr) {
        throw std::invalid_argument("a scene document is read into a scene");
    }
    v3d::database::Database database;
    if (!database.open(path, v3d::database::Database::Mode::ReadOnly)) {
        return v3d::type::fail("No scene to read at " + path + ": " + database.error());
    }

    internal::Loaded loaded;
    std::int32_t version = 0;
    const std::expected<void, v3d::type::Failure> understood = header(&database, nullptr, &version)
        .and_then([&]() { return internal::loadMaterials(&database, version, &loaded); })
        .and_then([&]() { return loadGeometry(&database, version, &loaded); })
        .and_then([&]() { return load(&database, version, &loaded); })
        .and_then([&]() { return internal::loadDeformers(&database, version, scene->kinds(), &loaded); })
        .and_then([&]() { return loadAnimation(&database, version, &loaded); })
        .and_then([&]() { return loadSettings(&database, &loaded); });
    if (!understood) {
        return v3d::type::fail("Cannot read the scene " + path + ": " + understood.error().reason);
    }

    // the scene is replaced only once the whole document is understood
    scene->clear();
    std::map<std::int64_t, unsigned int> ids;
    // a name another item already holds is made unique as the item is added
    std::set<std::int64_t> renamed;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        const std::string read = item->name();
        ids[item->documentId()] = scene->add(item);
        if (item->name() != read) {
            renamed.insert(item->documentId());
        }
    }
    for (const auto& [child, parent] : loaded.parents) {
        scene->parent(ids.at(child), ids.at(parent));
    }
    // a 2D joint's name in its rig is made unique once its figure is known
    for (const scene::RigName& name : scene::settle(*scene)) {
        name.joint->givenName(name.after);
        renamed.insert(name.joint->documentId());
    }
    curves_.clear();
    for (const internal::Loaded::Animated& animated : loaded.curves) {
        scene->curve(ids.at(animated.owner), animated.path, animated.curve);
        curves_[std::make_pair(animated.owner, animated.path)] = animated.curve;
    }
    // a material whose name another holds is given one of its own as it is added, and the next
    // write finds it differs from its row
    materials_.clear();
    for (const boost::shared_ptr<const v3d::material::Material>& material : loaded.materials) {
        scene->add(*material);
        materials_[material->id] = material;
    }
    scene->nextDocumentId(loaded.next);
    scene->timeline(loaded.timeline);
    scene->renderSettings(loaded.render);
    scene->length(loaded.length);
    scene->frame(loaded.timeline.frame);

    // the document holds what was just read, so the next write to it starts from here. A renamed
    // item's row holds its old name. A row at an earlier version of its kind is not in the form
    // this build writes. Each is held as no item, so the next write rewrites it
    path_ = path;
    saved_.clear();
    std::int64_t position = 0;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        const auto above = loaded.parents.find(item->documentId());
        const bool stale = renamed.contains(item->documentId()) || loaded.older.contains(item->documentId());
        const boost::weak_ptr<scene::item::Item> held = stale ? boost::weak_ptr<scene::item::Item>() : item;
        saved_[item->documentId()] = Saved{ .item = held, .revision = item->revision(), .position = position++,
            .parent = above == loaded.parents.end() ? 0 : above->second };
    }
    // a geometry at an earlier version keeps its id, and the next write rewrites it at this one
    geometries_.clear();
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (const std::int64_t id = mesh ? loaded.records.idOf(*mesh->geometry()) : 0; id != 0) {
            geometries_[id] = SavedGeometry{ .geometry = mesh->geometry(), .changes = mesh->geometry()->changes(),
                .current = !loaded.olderGeometry.contains(id) };
        }
    }
    logger_->get()->info("read {} items from {}", scene->count(), path);
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Scene::write(const std::string& path, const scene::Scene& scene) {
    boost::system::error_code error;
    const bool existed = boost::filesystem::exists(path, error);

    std::expected<void, v3d::type::Failure> written;
    Written what;
    std::map<std::int64_t, Saved> after;
    SavedCurves animated;
    SavedGeometries geometry;
    SavedMaterials materials;
    {
        v3d::database::Database database;
        bool fresh = false;
        std::int32_t version = 0;
        if (!database.open(path, v3d::database::Database::Mode::Create)) {
            written = v3d::type::fail(database.error());
        } else if (written = header(&database, &fresh, &version); written) {
            // only the document this store last wrote or read can take just the changes.
            // Anything else, a document another store wrote included, is written whole
            what.whole = fresh || !existed || path != path_;
            const std::map<std::int64_t, Saved> none;
            const SavedGeometries noGeometry;
            v3d::database::Transaction transaction(&database);
            // a step the database runs gives its reason in the database's error
            const auto ran = [&database](bool done) -> std::expected<void, v3d::type::Failure> {
                return done ? std::expected<void, v3d::type::Failure>() : v3d::type::fail(database.error());
            };
            written = ran(transaction.active() &&
                    (fresh ? database.execute(SCHEMA) && database.applicationId(APPLICATION_ID) &&
                        database.userVersion(SCHEMA_VERSION) : migrate(&database, version)) &&
                    (!what.whole || database.execute("DELETE FROM curves; DELETE FROM buffers; DELETE FROM items; DELETE FROM meta; "
                        "DELETE FROM geometry_buffers; DELETE FROM geometry; DELETE FROM materials;")))
                .and_then([&]() {
                    return store(&database, scene, what.whole ? none : saved_, &after, what.whole ? noGeometry : geometries_, &geometry, &what);
                })
                .and_then([&]() { return storeAnimation(&database, scene, what.whole ? SavedCurves() : curves_, &animated, &what); })
                .and_then([&]() { return internal::storeMaterials(&database, scene, what.whole ? SavedMaterials() : materials_, &materials, &what); })
                .and_then([&]() { return ran(transaction.commit()); });
        }
    }

    if (!written) {
        // a document that this write made is not left behind empty, and a document that may
        // now be other than the store remembers is written whole next time
        if (!existed) {
            boost::filesystem::remove(path, error);
        }
        path_.clear();
        saved_.clear();
        curves_.clear();
        geometries_.clear();
        materials_.clear();
        return v3d::type::fail("Cannot write the scene " + path + ": " + written.error().reason);
    }
    path_ = path;
    saved_ = std::move(after);
    curves_ = std::move(animated);
    geometries_ = std::move(geometry);
    materials_ = std::move(materials);
    written_ = what;
    logger_->get()->info("wrote {} of {} items to {}", what.rows, scene.count(), path);
    return {};
}

/**
 **/
const Scene::Written& Scene::written() const noexcept {
    return written_;
}

};  // namespace v3d::editor::store
