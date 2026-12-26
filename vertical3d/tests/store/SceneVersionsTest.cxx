/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Primitives.h>
#include <api/database/Database.h>
#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <cstddef>
#include <expected>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>

namespace v3d::editor::store::scenes {
namespace {

/**
 * Write a document at an earlier schema version, as the build that wrote that version did. It
 * copies a document this build wrote. Every row is at the first version of its kind, each mesh
 * holds its geometry in its own row, and only that version's columns and tables are made.
 **/
void writeAtVersion(const Scratch& source, const Scratch& old, int version) {
    std::string columns = "id INTEGER PRIMARY KEY, position INTEGER NOT NULL, kind TEXT NOT NULL, type_version INTEGER NOT NULL,"
        " tx REAL NOT NULL, ty REAL NOT NULL, tz REAL NOT NULL, rx REAL NOT NULL, ry REAL NOT NULL, rz REAL NOT NULL, rw REAL NOT NULL,"
        " sx REAL NOT NULL, sy REAL NOT NULL, sz REAL NOT NULL, payload TEXT NOT NULL CHECK (json_valid(payload))";
    std::string copied = "i.id, i.position, i.kind, 1, i.tx, i.ty, i.tz, i.rx, i.ry, i.rz, i.rw, i.sx, i.sy, i.sz,"
        " json_remove(i.payload, '$.order', '$.geometry', '$.materials')";
    if (version >= 2) {
        columns += ", parent INTEGER REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED";
        copied += ", i.parent";
    }
    if (version >= 4) {
        columns += ", name TEXT NOT NULL DEFAULT ''";
        copied += ", i.name";
    }
    if (version >= 5) {
        columns += ", views INTEGER NOT NULL DEFAULT 1 CHECK (views IN (0, 1)), renders INTEGER NOT NULL DEFAULT 1 CHECK (renders IN (0, 1))";
        copied += ", i.views, i.renders";
    }
    std::string sql = "CREATE TABLE meta (key TEXT PRIMARY KEY NOT NULL, value ANY NOT NULL) STRICT;"
        "CREATE TABLE items (" + columns + ") STRICT;"
        "CREATE TABLE buffers (item INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
        "  role TEXT NOT NULL, count INTEGER NOT NULL CHECK (count >= 0), data BLOB NOT NULL,"
        "  PRIMARY KEY (item, role)) STRICT;";
    if (version >= 3) {
        sql += "CREATE TABLE curves (owner INTEGER NOT NULL REFERENCES items(id) DEFERRABLE INITIALLY DEFERRED,"
            "  property TEXT NOT NULL, type_version INTEGER NOT NULL, count INTEGER NOT NULL CHECK (count >= 0), keys BLOB NOT NULL,"
            "  PRIMARY KEY (owner, property)) STRICT;";
    }
    sql += "ATTACH DATABASE '" + source.path() + "' AS source;"
        "INSERT INTO items SELECT " + copied + " FROM source.items AS i;"
        "INSERT INTO buffers SELECT i.id, g.role, g.count, g.data FROM source.items AS i"
        "  JOIN source.geometry_buffers AS g ON g.geometry = i.payload ->> '$.geometry'"
        "  WHERE i.kind = 'mesh' AND g.role IN ('vertices', 'edges', 'faces');"
        "INSERT INTO meta SELECT * FROM source.meta;";
    if (version >= 3) {
        sql += "INSERT INTO curves SELECT * FROM source.curves;";
    }
    sql += "DETACH DATABASE source; PRAGMA user_version = " + std::to_string(version) + ";";

    v3d::database::Database database;
    BOOST_REQUIRE(database.open(old.path(), v3d::database::Database::Mode::Create));
    BOOST_REQUIRE_MESSAGE(database.execute(sql), database.error());
    BOOST_REQUIRE(database.applicationId(v3d::editor::store::Scene::APPLICATION_ID));
}

BOOST_AUTO_TEST_CASE(store_reads_and_migrates_version_1_test) {
    const Scratch scratch("version_1");
    {
        // the tables as version 1 made them, which had no parent column
        v3d::database::Database database;
        BOOST_REQUIRE(database.open(scratch.path(), v3d::database::Database::Mode::Create));
        BOOST_REQUIRE_MESSAGE(database.execute(
            "CREATE TABLE meta (key TEXT PRIMARY KEY NOT NULL, value ANY NOT NULL) STRICT;"
            "CREATE TABLE items (id INTEGER PRIMARY KEY, position INTEGER NOT NULL, kind TEXT NOT NULL,"
            "  type_version INTEGER NOT NULL, tx REAL NOT NULL, ty REAL NOT NULL, tz REAL NOT NULL,"
            "  rx REAL NOT NULL, ry REAL NOT NULL, rz REAL NOT NULL, rw REAL NOT NULL,"
            "  sx REAL NOT NULL, sy REAL NOT NULL, sz REAL NOT NULL,"
            "  payload TEXT NOT NULL CHECK (json_valid(payload))) STRICT;"
            "CREATE TABLE buffers (item INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,"
            "  role TEXT NOT NULL, count INTEGER NOT NULL CHECK (count >= 0), data BLOB NOT NULL,"
            "  PRIMARY KEY (item, role)) STRICT;"
            "INSERT INTO items VALUES (1, 0, 'light', 1, 2, 0, 0, 0, 0, 0, 1, 1, 1, 1,"
            "  '{\"type\": \"point\", \"colour\": [1, 1, 1], \"intensity\": 1, \"cone\": 0.5236, \"delta\": 0.0873}');"
            "INSERT INTO meta VALUES ('next_id', 2);"
            "PRAGMA user_version = 1;"), database.error());
        BOOST_REQUIRE(database.applicationId(v3d::editor::store::Scene::APPLICATION_ID));
    }

    // a read takes the document as it is, with every item at the top of the scene
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE_EQUAL(scene.count(), 1U);
    BOOST_CHECK(!scene.parent(scene.items()[0]->id()));
    // the light was saved with no name, and the scene calls it by its kind. It is shown in the
    // views and in renders, as everything was before an item could be hidden
    BOOST_CHECK_EQUAL(scene.items()[0]->name(), "Light");
    BOOST_CHECK(scene.items()[0]->shown() == v3d::editor::scene::item::Item::Shown{});
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), 1);

    // the first write to it brings its tables up to date, and can then save a parent and a
    // curve
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    group->name("Rig");
    scene.add(group);
    scene.parent(scene.items()[0]->id(), group->id());
    v3d::animation::Curve curve;
    curve.set(3.0F, 1.0F);
    BOOST_REQUIRE(scene.curve(group->id(), "rotation.y", curve));
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 2U);
    BOOST_CHECK(read.parent(read.items()[0]->id()) == read.items()[1]);
    BOOST_CHECK_EQUAL(read.items()[0]->name(), "Light");
    BOOST_CHECK_EQUAL(read.items()[1]->name(), "Rig");
    BOOST_CHECK(read.curves(read.items()[1]->id()).at("rotation.y") == curve);
}

/**
 * A document of each schema version from 1 to 5 reads with what its version holds. Its first
 * write takes it to the latest version in the same transaction. Every row is then at its kind's
 * version, and each mesh's geometry is a record of its own.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_migrates_every_version_test) {
    const Scratch source("versions_source");
    v3d::editor::scene::Scene written;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> box = item(v3d::brep::cube());
    box->translation(glm::vec3(1.5F, -2.0F, 0.25F));
    box->rotation(glm::angleAxis(0.7F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F))));
    box->scale(glm::vec3(2.0F, 0.5F, 3.0F));
    box->name("Box");
    box->shown({ .views = false, .renders = true });
    written.add(box);
    const boost::shared_ptr<v3d::editor::scene::item::Group> rig = boost::make_shared<v3d::editor::scene::item::Group>();
    rig->name("Rig");
    written.add(rig);
    const boost::shared_ptr<v3d::editor::scene::item::Light> lamp = boost::make_shared<v3d::editor::scene::item::Light>();
    lamp->name("Lamp");
    lamp->translation(glm::vec3(0.0F, 3.0F, 0.0F));
    written.add(lamp);
    BOOST_REQUIRE(written.parent(lamp->id(), rig->id()));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(9.0F, 4.0F);
    BOOST_REQUIRE(written.curve(lamp->id(), "translation.x", curve));
    v3d::editor::store::Scene writer(logger());
    BOOST_REQUIRE(writer.write(source.path(), written).has_value());

    for (int version = 1; version <= 5; version++) {
        BOOST_TEST_CONTEXT("version " << version) {
            const Scratch old("version_" + std::to_string(version));
            writeAtVersion(source, old, version);

            // the read takes the document as it is, and every item keeps its placement and the
            // mesh its geometry. Each turns in the order a new item takes
            v3d::editor::store::Scene store(logger());
            v3d::editor::scene::Scene scene;
            const std::expected<void, v3d::type::Failure> read = store.read(old.path(), &scene);
            BOOST_REQUIRE_MESSAGE(read.has_value(), (read.has_value() ? std::string() : read.error().reason));
            BOOST_REQUIRE_EQUAL(scene.count(), 3U);
            for (std::size_t index = 0; index < scene.count(); index++) {
                const boost::shared_ptr<v3d::editor::scene::item::Item>& each = scene.items()[index];
                const boost::shared_ptr<v3d::editor::scene::item::Item>& expected = written.items()[index];
                BOOST_CHECK(each->kind() == expected->kind());
                BOOST_CHECK(each->order() == v3d::editor::scene::item::Item::Order::XYZ);
                BOOST_CHECK(each->translation() == expected->translation());
                BOOST_CHECK(each->rotation() == expected->rotation());
                BOOST_CHECK(each->scale() == expected->scale());
                BOOST_CHECK_EQUAL(each->name(), version >= 4 ? expected->name() : v3d::editor::scene::item::name(expected->kind()));
            }
            sameGeometry(*box->geometry(), *v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene.items()[0])->geometry());
            BOOST_CHECK_EQUAL(static_cast<bool>(scene.parent(scene.items()[2]->id())), version >= 2);
            BOOST_CHECK_EQUAL(scene.curves(scene.items()[2]->id()).size(), version >= 3 ? 1U : 0U);
            BOOST_CHECK(scene.items()[0]->shown() == (version >= 5 ? box->shown() : v3d::editor::scene::item::Item::Shown{}));
            BOOST_CHECK_EQUAL(query(old, "PRAGMA user_version"), version);

            // the first write takes it to the latest version. It rewrites every row, though no
            // item changed
            BOOST_REQUIRE(store.write(old.path(), scene).has_value());
            BOOST_CHECK(!store.written().whole);
            BOOST_CHECK_EQUAL(store.written().rows, 3U);
            BOOST_CHECK_EQUAL(store.written().geometries, 1U);
            BOOST_CHECK_EQUAL(query(old, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
            BOOST_CHECK_EQUAL(query(old, "SELECT count(*) FROM items WHERE type_version = iif(kind = 'mesh', 3, 2)"), 3);
            BOOST_CHECK_EQUAL(query(old, "SELECT count(*) FROM buffers"), 0);
            BOOST_CHECK_EQUAL(query(old, "SELECT count(*) FROM geometry"), 1);

            // and it reads back as the scene it was written from
            v3d::editor::store::Scene reader(logger());
            v3d::editor::scene::Scene again;
            BOOST_REQUIRE(reader.read(old.path(), &again).has_value());
            BOOST_REQUIRE_EQUAL(again.count(), 3U);
            for (std::size_t index = 0; index < again.count(); index++) {
                same(scene.items()[index], again.items()[index]);
            }
            BOOST_CHECK_EQUAL(again.curves(again.items()[2]->id()).size(), scene.curves(scene.items()[2]->id()).size());
        }
    }
}

/**
 * A document of version 6 has no materials table, and its meshes and geometries name no slots. It
 * reads with no materials. Its first write adds the table and rewrites each mesh and each geometry
 * and no other row, whether or not the scene has a material by then.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_migrates_version_6_test) {
    for (const bool added : { false, true }) {
        BOOST_TEST_CONTEXT((added ? "with a material added" : "unchanged")) {
            const Scratch scratch("version_6");
            v3d::editor::store::Scene writer(logger());
            const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
            BOOST_REQUIRE(writer.write(scratch.path(), *written).has_value());
            alter(scratch, std::string(DROP_FIGURES) + "DROP TABLE materials; DROP TABLE deformers; PRAGMA user_version = 6;"
                "DELETE FROM geometry_buffers WHERE role IN ('slots', 'groups'); UPDATE geometry SET type_version = 2;"
                "UPDATE items SET type_version = 2, payload = json_remove(payload, '$.materials')");

            v3d::editor::store::Scene store(logger());
            v3d::editor::scene::Scene scene;
            const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
            BOOST_REQUIRE_MESSAGE(read.has_value(), (read.has_value() ? std::string() : read.error().reason));
            BOOST_REQUIRE_EQUAL(scene.count(), written->count());
            BOOST_CHECK(scene.materials().empty());
            for (std::size_t index = 0; index < scene.count(); index++) {
                same(written->items()[index], scene.items()[index]);
            }
            BOOST_CHECK(scene.mesh(scene.items()[0]->id())->geometry()->slots().empty());
            BOOST_CHECK(scene.mesh(scene.items()[0]->id())->materials().empty());
            BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), 6);

            if (added) {
                scene.add(v3d::material::Material::make("Gold"));
            }
            BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
            BOOST_CHECK(!store.written().whole);
            BOOST_CHECK_EQUAL(store.written().rows, 2U);
            BOOST_CHECK_EQUAL(store.written().geometries, 2U);
            BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE type_version = iif(kind = 'mesh', 3, 2)"), 4);
            BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
            BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM materials"), added ? 1 : 0);
            v3d::editor::store::Scene reader(logger());
            v3d::editor::scene::Scene again;
            BOOST_REQUIRE(reader.read(scratch.path(), &again).has_value());
            BOOST_CHECK_EQUAL(again.count(), scene.count());
            BOOST_CHECK_EQUAL(again.materials().size(), added ? 1U : 0U);
        }
    }
}

/**
 * A geometry at version 1 has its three blobs alone, and reads with no attributes, so every face
 * is flat. The first write rewrites it at the version this build writes, under its id, though
 * nothing changed.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_rewrites_geometry_version_1_test) {
    const Scratch scratch("geometry_version_1");
    v3d::editor::scene::Scene written;
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    written.add(item(cube));
    written.add(item(cube));
    v3d::editor::store::Scene writer(logger());
    BOOST_REQUIRE(writer.write(scratch.path(), written).has_value());
    alter(scratch, "UPDATE geometry SET type_version = 1; DELETE FROM geometry_buffers WHERE role LIKE 'attribute %' OR role IN ('slots', 'groups')");

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE_EQUAL(scene.count(), 2U);
    const boost::shared_ptr<v3d::brep::BRep> read = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene.items()[0])->geometry();
    sameGeometry(*cube, *read);
    BOOST_CHECK(read->attributes().layers().empty());
    BOOST_CHECK(read->validateStrict().has_value());

    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry WHERE type_version = 4"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry WHERE id = (SELECT payload ->> '$.geometry' FROM items LIMIT 1)"), 1);

    // the next write has nothing to rewrite
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(store.written().geometries, 0U);
    v3d::editor::store::Scene reader(logger());
    v3d::editor::scene::Scene again;
    BOOST_REQUIRE(reader.read(scratch.path(), &again).has_value());
    same(scene.items()[0], again.items()[0]);
    BOOST_CHECK(v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(again.items()[0])->geometry() ==
        v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(again.items()[1])->geometry());
}

};  // namespace
};  // namespace v3d::editor::store::scenes
