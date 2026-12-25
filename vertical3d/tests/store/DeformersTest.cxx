/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::store::scenes {
namespace {

/**
 * A scene of two meshes that share a cube. The first has two deformers, the later id first and one
 * of them off, and a curve on one of their numbers.
 **/
boost::shared_ptr<v3d::editor::scene::Scene> bent() {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    v3d::editor::test::deformable(scene.get());
    const boost::shared_ptr<v3d::brep::BRep> cube = v3d::brep::cube();
    scene->add(item(cube));
    scene->add(item(cube));
    v3d::editor::scene::deform::Stack stack;
    stack.add({ .id = 11, .name = "Twist it", .kind = scene->kinds().named("turn"), .on = false, .numbers = { { "angle", -12.5F } } });
    stack.add({ .id = 10, .name = "Offset", .kind = scene->kinds().named("offset"), .numbers = { { "x", 0.1F } } });
    scene->nextDocumentId(12);
    BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(9.0F, 4.0F);
    BOOST_REQUIRE(scene->curve(scene->items()[0]->id(), "deformer.10.x", curve));
    return scene;
}

/**
 * Why a document is refused, or nothing when it is read.
 **/
std::string refusal(const Scratch& scratch) {
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    v3d::editor::test::deformable(&scene);
    const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
    BOOST_CHECK_EQUAL(read.has_value(), scene.count() == 2);
    return read ? std::string() : read.error().reason;
}

/**
 * Deformers are saved with their order, switches, numbers and curves. A change to them rewrites
 * their item's row alone, and one taken out leaves the document.
 **/
BOOST_AUTO_TEST_CASE(store_saves_deformers_test) {
    const Scratch scratch("deformers");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = bent();
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformers"), 2);

    v3d::editor::scene::Scene read;
    v3d::editor::test::deformable(&read);
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    const auto same = [&]() {
        BOOST_REQUIRE_EQUAL(read.count(), 2U);
        for (const std::size_t each : { 0U, 1U }) {
            // each scene has kinds of its own, so the deformers are compared but for theirs
            const std::vector<v3d::editor::scene::deform::Deformer>& expected = scene->mesh(scene->items()[each]->id())->deformers().deformers();
            const std::vector<v3d::editor::scene::deform::Deformer>& actual = read.mesh(read.items()[each]->id())->deformers().deformers();
            BOOST_REQUIRE_EQUAL(expected.size(), actual.size());
            for (std::size_t place = 0; place < expected.size(); place++) {
                BOOST_CHECK_EQUAL(expected[place].id, actual[place].id);
                BOOST_CHECK_EQUAL(expected[place].name, actual[place].name);
                BOOST_CHECK_EQUAL(expected[place].kind->name(), actual[place].kind->name());
                BOOST_CHECK_EQUAL(expected[place].on, actual[place].on);
                BOOST_CHECK(expected[place].numbers == actual[place].numbers);
            }
            BOOST_CHECK(scene->curves(scene->items()[each]->id()) == read.curves(read.items()[each]->id()));
        }
    };
    same();
    BOOST_CHECK_EQUAL(read.nextDocumentId(), 12);
    BOOST_CHECK(read.evaluate(9.0F).shape(*read.mesh(read.items()[0]->id())).geometry->vertex(0)->point() ==
        scene->evaluate(9.0F).shape(*scene->mesh(scene->items()[0]->id())).geometry->vertex(0)->point());

    v3d::editor::scene::deform::Stack stack = scene->mesh(scene->items()[0]->id())->deformers();
    BOOST_REQUIRE(stack.remove(10));
    BOOST_REQUIRE(stack.enable(11, true));
    BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(store.written().geometries, 0U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformers"), 1);
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    same();

    // an item taken out takes its deformers with it
    scene->remove(scene->items()[0]->id());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformers"), 0);
}

/**
 * A document of version 7 has no deformers table, and reads with no deformers. Its first write
 * adds the table and rewrites no row, and can save a deformer.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_migrates_version_7_test) {
    for (const bool added : { false, true }) {
        BOOST_TEST_CONTEXT((added ? "with a deformer added" : "unchanged")) {
            const Scratch scratch("version_7");
            v3d::editor::store::Scene writer(logger());
            const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
            BOOST_REQUIRE(writer.write(scratch.path(), *written).has_value());
            alter(scratch, std::string(DROP_FIGURES) + "DROP TABLE deformers; PRAGMA user_version = 7");

            v3d::editor::store::Scene store(logger());
            v3d::editor::scene::Scene scene;
            v3d::editor::test::deformable(&scene);
            const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
            BOOST_REQUIRE_MESSAGE(read.has_value(), (read.has_value() ? std::string() : read.error().reason));
            BOOST_REQUIRE_EQUAL(scene.count(), written->count());
            for (std::size_t index = 0; index < scene.count(); index++) {
                same(written->items()[index], scene.items()[index]);
                BOOST_CHECK(written->evaluate(1.0F).placed(written->items()[index]->id()).world == scene.evaluate(1.0F).placed(scene.items()[index]->id()).world);
            }
            const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = scene.mesh(scene.items()[0]->id());
            BOOST_REQUIRE(mesh);
            BOOST_CHECK(mesh->deformers().empty());
            BOOST_CHECK(scene.evaluate(1.0F).shape(*mesh).geometry == mesh->geometry());
            BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), 7);

            if (added) {
                BOOST_REQUIRE(scene.deformers(mesh->id(), v3d::editor::test::offset(scene.nextDocumentId(), 2.0F)));
                scene.nextDocumentId(scene.nextDocumentId() + 1);
            }
            BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
            BOOST_CHECK(!store.written().whole);
            BOOST_CHECK_EQUAL(store.written().rows, added ? 1U : 0U);
            BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
            BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformers"), added ? 1 : 0);

            v3d::editor::store::Scene reader(logger());
            v3d::editor::scene::Scene again;
            v3d::editor::test::deformable(&again);
            BOOST_REQUIRE(reader.read(scratch.path(), &again).has_value());
            BOOST_CHECK_EQUAL(again.mesh(again.items()[0]->id())->deformers().empty(), !added);
        }
    }
}

/**
 * A deformer this build cannot run as it was saved is refused, and the reason names it.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_damaged_deformer_test) {
    struct Damage final {
        const char* said;
        const char* sql;
    };
    const std::vector<Damage> damages = {
        { "deformer 10 of item 1: its kind, bend, is not one this build reads", "UPDATE deformers SET kind = 'bend' WHERE id = 10" },
        { "it was written by a later build", "UPDATE deformers SET type_version = 2" },
        { "it has no version this build can read", "UPDATE deformers SET type_version = 0" },
        { "its payload is not an object", "UPDATE deformers SET payload = '3'" },
        { "its payload has no numbers", "UPDATE deformers SET payload = '{}'" },
        { "its numbers are not an object", "UPDATE deformers SET payload = '{\"numbers\": []}'" },
        { "has no angle", "UPDATE deformers SET payload = json_remove(payload, '$.numbers.angle') WHERE id = 11" },
        { "its payload has a field its version does not define", "UPDATE deformers SET payload = json_set(payload, '$.numbers.bias', 1) WHERE id = 10" },
        { "its x is not a finite number", "UPDATE deformers SET payload = json_set(payload, '$.numbers.x', 'far') WHERE id = 10" },
        { "one of its numbers is out of range", "UPDATE deformers SET payload = json_set(payload, '$.numbers.x', 11) WHERE id = 10" },
        { "it has no name", "UPDATE deformers SET name = '' WHERE id = 10" },
        { "another of its item's is named Offset", "UPDATE deformers SET name = 'Offset'" },
        { "its id is not one the document has given", "UPDATE meta SET value = 11 WHERE key = 'next_id'" },
        { "deformer.10.x of item", "DELETE FROM deformers WHERE id = 10" },
        { "its item is not a mesh",
            "INSERT INTO items SELECT 5, 9, 'group', 2, tx, ty, tz, rx, ry, rz, rw, sx, sy, sz, '{\"order\": \"XYZ\"}', NULL, 'Rig', 1, 1 "
            "FROM items WHERE id = 1; UPDATE deformers SET item = 5" },
    };
    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.said) {
            const Scratch scratch("deformer_damaged");
            BOOST_REQUIRE(store.write(scratch.path(), *bent()).has_value());
            BOOST_REQUIRE_EQUAL(refusal(scratch), "");
            alter(scratch, damage.sql);
            const std::string said = refusal(scratch);
            BOOST_CHECK_MESSAGE(said.find(damage.said) != std::string::npos, said);
        }
    }
}

};  // namespace
};  // namespace v3d::editor::store::scenes
