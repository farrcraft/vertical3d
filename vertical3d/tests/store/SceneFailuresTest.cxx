/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/database/Database.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <expected>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::store::scenes {
namespace {

/**
 * A document damaged one way, and what the damage is.
 **/
struct Damage {
    const char* what;
    const char* sql;
};

/**
 * A copy of a document's first geometry that no mesh refers to.
 **/
const char* const ORPHAN = "INSERT INTO geometry SELECT 99, type_version FROM geometry WHERE id = (SELECT min(id) FROM geometry);"
"INSERT INTO geometry_buffers SELECT 99, role, count, data FROM geometry_buffers WHERE geometry = (SELECT min(id) FROM geometry)";

BOOST_AUTO_TEST_CASE(store_missing_document_test) {
    const Scratch scratch("missing");
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_CHECK(!store.read(scratch.path(), &scene).has_value());

    // a read never makes a document
    BOOST_CHECK(!boost::filesystem::exists(scratch.path()));
    BOOST_CHECK_THROW(std::ignore = store.read(scratch.path(), nullptr), std::invalid_argument);
}

BOOST_AUTO_TEST_CASE(store_refuses_another_programs_database_test) {
    const Scratch scratch("foreign");
    {
        v3d::database::Database database;
        BOOST_REQUIRE(database.open(scratch.path(), v3d::database::Database::Mode::Create));
        BOOST_REQUIRE(database.execute("CREATE TABLE theirs (value INTEGER); INSERT INTO theirs VALUES (7);"));
    }
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_CHECK(!store.read(scratch.path(), &scene).has_value());

    // and a write does not overwrite it
    BOOST_CHECK(!store.write(scratch.path(), *everyKind()).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT value FROM theirs"), 7);
}

BOOST_AUTO_TEST_CASE(store_refuses_a_damaged_document_test) {
    const std::vector<Damage> damages = {
        { "a light out of range", "UPDATE items SET payload = json_set(payload, '$.intensity', -1) WHERE kind = 'light'" },
        { "a light missing a field", "UPDATE items SET payload = json_remove(payload, '$.delta') WHERE kind = 'light'" },
        { "a light with a field its version does not have",
            "UPDATE items SET payload = json_set(payload, '$.falloff', 2) WHERE kind = 'light'" },
        { "a light of an unknown type", "UPDATE items SET payload = json_set(payload, '$.type', 'area') WHERE kind = 'light'" },
        { "a camera with a lens out of range",
            "UPDATE items SET payload = json_set(payload, '$.clipping', json('[5, 1]')) WHERE kind = 'camera'" },
        { "a camera from a later build", "UPDATE items SET type_version = 3 WHERE kind = 'camera'" },
        { "a mesh at a version no build wrote", "UPDATE items SET type_version = 0 WHERE kind = 'mesh'" },
        { "a mesh with a field its version does not have", "UPDATE items SET payload = json_set(payload, '$.smooth', true) WHERE kind = 'mesh'" },
        { "a mesh with no geometry", "UPDATE items SET payload = json_remove(payload, '$.geometry') WHERE kind = 'mesh'" },
        { "a mesh whose geometry the document does not hold",
            "UPDATE items SET payload = json_set(payload, '$.geometry', 99) WHERE kind = 'mesh'" },
        { "a mesh at its version with blobs of its own",
            "INSERT INTO buffers (item, role, count, data) SELECT id, 'vertices', 0, X'' FROM items WHERE kind = 'mesh'" },
        { "an item with no order", "UPDATE items SET payload = json_remove(payload, '$.order') WHERE kind = 'light'" },
        { "an order that is not one of the six", "UPDATE items SET payload = json_set(payload, '$.order', 'XXY') WHERE kind = 'light'" },
        { "a geometry missing a blob", "DELETE FROM geometry_buffers WHERE role = 'faces' AND geometry = (SELECT min(id) FROM geometry)" },
        { "a geometry whose blob is short", "UPDATE geometry_buffers SET count = count + 1 WHERE role = 'vertices'" },
        { "a geometry from a later build", "UPDATE geometry SET type_version = 4" },
        { "a geometry at version 2 with slots", "UPDATE geometry SET type_version = 2" },
        { "a geometry with no slots", "DELETE FROM geometry_buffers WHERE role = 'slots'" },
        { "a slot with no name", "UPDATE geometry_buffers SET count = 1, data = X'00000000' WHERE role = 'slots'" },
        { "two slots of one name", "UPDATE geometry_buffers SET count = 2, data = X'01000000610100000061' WHERE role = 'slots'" },
        { "a slot whose name runs past its blob", "UPDATE geometry_buffers SET count = 1, data = X'0200000061' WHERE role = 'slots'" },
        { "slots that do not fill their blob", "UPDATE geometry_buffers SET count = 1, data = X'010000006161' WHERE role = 'slots'" },
        { "slots fewer than their count", "UPDATE geometry_buffers SET count = 2, data = X'0100000061' WHERE role = 'slots'" },
        { "a mesh with no materials", "UPDATE items SET payload = json_remove(payload, '$.materials') WHERE kind = 'mesh'" },
        { "a mesh whose materials are a list", "UPDATE items SET payload = json_set(payload, '$.materials', json('[]')) WHERE kind = 'mesh'" },
        { "a mesh with a material on a slot its geometry does not have",
            "UPDATE items SET payload = json_set(payload, '$.materials', json('{\"trim\": \"\"}')) WHERE kind = 'mesh'" },
        { "a geometry at version 1 with attributes", "UPDATE geometry SET type_version = 1" },
        { "an attribute out of its order", "UPDATE geometry_buffers SET role = 'attribute 1' WHERE role = 'attribute 0'" },
        { "an attribute of a type there is not",
            "UPDATE geometry_buffers SET data = unhex(hex(substr(data, 1, 4)) || '08000000' || hex(substr(data, 9))) WHERE role = 'attribute 0'" },
        { "an attribute on a domain there is not",
            "UPDATE geometry_buffers SET data = unhex('04000000' || hex(substr(data, 5))) WHERE role = 'attribute 0'" },
        { "an attribute whose blob is short", "UPDATE geometry_buffers SET count = count + 1 WHERE role = 'attribute 0'" },
        { "an attribute whose name runs past its blob",
            "UPDATE geometry_buffers SET data = unhex(hex(substr(data, 1, 8)) || 'FFFFFFFF' || hex(substr(data, 13))) WHERE role = 'attribute 0'" },
        { "an attribute with a value short for each part",
            "UPDATE geometry_buffers SET count = count - 1, data = substr(data, 1, length(data) - 8) WHERE role = 'attribute 0'" },
        { "an attribute with no name",
            "UPDATE geometry_buffers SET data = unhex(hex(substr(data, 1, 8)) || '00000000' || hex(substr(data, 15))) WHERE role = 'attribute 0'" },
        { "an attribute value that is not finite",
            "UPDATE geometry_buffers SET data = unhex(hex(substr(data, 1, 14)) || '0000C07F' || hex(substr(data, 19))) WHERE role = 'attribute 0'" },
        { "two attributes of one name",
            "INSERT INTO geometry_buffers SELECT geometry, 'attribute 1', count, data FROM geometry_buffers WHERE role = 'attribute 0'" },
        { "a geometry no mesh refers to", ORPHAN },
        { "a blob that belongs to no geometry",
            "INSERT INTO geometry_buffers (geometry, role, count, data) SELECT min(id), 'extra', 0, X'' FROM geometry" },
        { "an unknown kind", "UPDATE items SET kind = 'teapot' WHERE kind = 'camera'" },
        { "a blob that belongs to no mesh",
            "INSERT INTO buffers (item, role, count, data) SELECT id, 'extra', 0, X'' FROM items WHERE kind = 'camera'" },
        { "a next id that is not above every id", "UPDATE meta SET value = 1 WHERE key = 'next_id'" },
        { "tables from a later build", "PRAGMA user_version = 10" },
        { "a curve on a property its owner does not have",
            "INSERT INTO curves SELECT id, 'lens.fov', 1, 0, X'' FROM items WHERE kind = 'light'" },
        { "a curve with no keys", "INSERT INTO curves SELECT id, 'translation.x', 1, 0, X'' FROM items WHERE kind = 'light'" },
        { "a curve from a later build",
            "INSERT INTO curves SELECT id, 'translation.x', 2, 0, X'' FROM items WHERE kind = 'light'" },
        { "a curve whose keys are short",
            "INSERT INTO curves SELECT id, 'translation.x', 1, 1, X'00' FROM items WHERE kind = 'light'" },
        { "a curve whose keys do not rise",
            "INSERT INTO curves SELECT id, 'translation.x', 1, 2, "
            "X'00000040000000000000000000000000020100000000803F00000000000000000000000002010000' "
            "FROM items WHERE kind = 'light'" },
        { "a key of an unknown interpolation",
            "INSERT INTO curves SELECT id, 'translation.x', 1, 1, X'0000803F00000000000000000000000009010000' "
            "FROM items WHERE kind = 'light'" },
        { "a timeline with no frame rate", "INSERT OR REPLACE INTO meta VALUES ('rate', 0.0)" },
        { "a frame outside the range", "INSERT OR REPLACE INTO meta VALUES ('frame', 500)" },
        { "a picture with no width", "INSERT OR REPLACE INTO meta VALUES ('render_width', 0)" },
        { "a picture with too many samples", "INSERT OR REPLACE INTO meta VALUES ('render_samples', 99)" },
        { "a device this build does not have", "INSERT OR REPLACE INTO meta VALUES ('render_device', 'tpu')" },
        { "tables at a version no build wrote", "PRAGMA user_version = 0" },
        { "another program's database", "PRAGMA application_id = 1" },
        { "an item that is its own parent", "UPDATE items SET parent = id WHERE kind = 'camera'" },
        { "a parent the document does not hold",
            "PRAGMA foreign_keys = OFF; UPDATE items SET parent = 99 WHERE kind = 'light'" },
        { "a group with a payload",
            "UPDATE items SET kind = 'group', payload = '{\"open\": true}' WHERE kind = 'camera'" },
    };

    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.what) {
            const Scratch scratch("damaged");
            BOOST_REQUIRE(store.write(scratch.path(), *everyKind()).has_value());
            alter(scratch, damage.sql);

            // the read fails whole, and the scene in memory is left as it was
            v3d::editor::scene::Scene scene;
            const boost::shared_ptr<v3d::editor::scene::item::Mesh> kept = item(v3d::brep::plane());
            scene.add(kept);
            BOOST_CHECK(!store.read(scratch.path(), &scene).has_value());
            BOOST_REQUIRE_EQUAL(scene.count(), 1U);
            BOOST_CHECK(scene.items()[0] == kept);
        }
    }
}

BOOST_AUTO_TEST_CASE(store_says_why_a_document_cannot_be_read_test) {
    // what is wrong with a document, as the reason says it
    const std::vector<Damage> damages = {
        { "its payload has no delta", "UPDATE items SET payload = json_remove(payload, '$.delta') WHERE kind = 'light'" },
        { "its vertices do not fill their blob exactly", "UPDATE geometry_buffers SET count = count + 1 WHERE role = 'vertices'" },
        { "its geometry is not one the document holds", "UPDATE items SET payload = json_set(payload, '$.geometry', 99) WHERE kind = 'mesh'" },
        { "it holds geometry no mesh refers to", ORPHAN },
        { "two attributes are named uv",
            "INSERT INTO geometry_buffers SELECT geometry, 'attribute 1', count, data FROM geometry_buffers WHERE role = 'attribute 0'" },
        { "its payload has no order", "UPDATE items SET payload = json_remove(payload, '$.order') WHERE kind = 'light'" },
        { "its kind, teapot, is not one this build reads", "UPDATE items SET kind = 'teapot' WHERE kind = 'camera'" },
        { "translation.x of item", "INSERT INTO curves SELECT id, 'translation.x', 1, 0, X'' FROM items WHERE kind = 'light'" },
        { "it was written by a later build", "PRAGMA user_version = 10" },
        { "its next id is missing", "UPDATE meta SET value = 1 WHERE key = 'next_id'" },
    };

    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.what) {
            const Scratch scratch("said");
            BOOST_REQUIRE(store.write(scratch.path(), *everyKind()).has_value());
            alter(scratch, damage.sql);

            v3d::editor::scene::Scene scene;
            const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
            BOOST_REQUIRE(!read.has_value());
            // the reason names the document, then what in it is wrong
            BOOST_CHECK_NE(read.error().reason.find(scratch.path()), std::string::npos);
            BOOST_CHECK_NE(read.error().reason.find(damage.what), std::string::npos);
        }
    }
}

BOOST_AUTO_TEST_CASE(store_refuses_a_dangling_reference_test) {
    const Scratch scratch("dangling");
    const boost::shared_ptr<v3d::brep::BRep> broken = v3d::brep::plane();
    v3d::brep::HalfEdge edge;
    edge.vertex(99);
    edge.face(0);
    edge.pair(v3d::brep::INVALID_ID);
    edge.next(0);
    broken->addEdge(edge);

    // the write keeps what it is given, and the read refuses what the wireframe would index past
    v3d::editor::scene::Scene written;
    written.add(item(broken));
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), written).has_value());
    v3d::editor::scene::Scene read;
    BOOST_CHECK(!store.read(scratch.path(), &read).has_value());
    BOOST_CHECK_EQUAL(read.count(), 0U);
}

BOOST_AUTO_TEST_CASE(store_says_why_a_write_failed_test) {
    const Scratch scratch("write_said");
    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    alter(scratch, "CREATE TRIGGER refuse BEFORE UPDATE ON items BEGIN SELECT RAISE(ABORT, 'held by a trigger'); END;");
    scene->remove(scene->items()[0]->id());
    const std::expected<void, v3d::type::Failure> written = store.write(scratch.path(), *scene);
    BOOST_REQUIRE(!written.has_value());
    BOOST_CHECK_NE(written.error().reason.find(scratch.path()), std::string::npos);
    BOOST_CHECK_NE(written.error().reason.find("held by a trigger"), std::string::npos);
}

BOOST_AUTO_TEST_CASE(store_failed_write_keeps_the_last_save_test) {
    const Scratch scratch("failed_write");
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene first;
    first.add(item(v3d::brep::plane()));
    BOOST_REQUIRE(store.write(scratch.path(), first).has_value());

    // a write that fails part way, after it has already replaced the meshes, leaves nothing of
    // itself behind
    alter(scratch, "CREATE TRIGGER refuse AFTER INSERT ON items WHEN NEW.kind = 'light' "
        "BEGIN SELECT RAISE(ABORT, 'refused'); END;");
    const boost::shared_ptr<v3d::editor::scene::Scene> second = everyKind();
    BOOST_CHECK(!store.write(scratch.path(), *second).has_value());

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 1U);
    same(first.items()[0], read.items()[0]);
}

};  // namespace
};  // namespace v3d::editor::store::scenes
