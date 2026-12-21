/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>

namespace v3d::editor::store::scenes {
namespace {

BOOST_AUTO_TEST_CASE(store_rewrite_test) {
    const Scratch scratch("rewrite");
    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    // a second write replaces the whole of the first, the geometry of a removed mesh included
    scene->remove(scene->items()[0]->id());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items"), 3);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers"), 4);

    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.items()[0]->kind() == v3d::editor::scene::item::Item::Kind::Camera);
}

BOOST_AUTO_TEST_CASE(store_writes_only_the_changes_test) {
    const Scratch scratch("changes");
    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 4U);

    // a save that changes nothing writes nothing
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(store.written().moved, 0U);
    BOOST_CHECK_EQUAL(store.written().removed, 0U);

    // a move writes the one row, and the change reads back
    scene->items()[1]->translation(glm::vec3(7.0F, 0.0F, 0.0F));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.items()[1]->translation() == glm::vec3(7.0F, 0.0F, 0.0F));

    // so does a change to a mesh's geometry made in place, once it is counted
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->items()[0]);
    cube->geometry()->vertex(0)->point(glm::vec3(3.0F));
    cube->geometry()->touch();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_CHECK(v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(read.items()[0])->geometry()->vertex(0)->point() == glm::vec3(3.0F));
}

BOOST_AUTO_TEST_CASE(store_removes_and_moves_rows_test) {
    const Scratch scratch("removes");
    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    // removing the first item deletes its row and its geometry, and the rest only change place
    const boost::shared_ptr<v3d::editor::scene::item::Item> cube = scene->items()[0];
    scene->remove(cube->id());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().removed, 1U);
    BOOST_CHECK_EQUAL(store.written().moved, 3U);
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(store.written().geometries, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items"), 3);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry"), 1);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM geometry_buffers"), 4);

    // putting it back, as a redone creation does, writes it again with its id
    scene->add(cube);
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.count(), 4U);
    same(cube, read.items()[3]);
    BOOST_CHECK(read.items()[0]->kind() == v3d::editor::scene::item::Item::Kind::Camera);
}

BOOST_AUTO_TEST_CASE(store_parent_change_moves_a_row_test) {
    const Scratch scratch("reparent");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    const boost::shared_ptr<v3d::editor::scene::item::Item> cube = scene->items()[0];
    const boost::shared_ptr<v3d::editor::scene::item::Item> light = scene->items()[2];
    scene->parent(light->id(), cube->id());
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    // a parent is the scene's rather than the item's, so a change to it alone moves the row
    // and writes nothing else
    scene->parent(light->id(), 0);
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(store.written().moved, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE parent IS NULL"), 4);

    // a changed parent is written beside its children, which still name it, in the same
    // write
    scene->parent(light->id(), cube->id());
    cube->translate(glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(store.written().moved, 1U);
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK(read.parent(read.items()[2]->id()) == read.items()[0]);
}

BOOST_AUTO_TEST_CASE(store_changed_curve_alone_test) {
    const Scratch scratch("curve_change");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    const v3d::editor::scene::Items kinds = scene->items();
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    BOOST_REQUIRE(scene->curve(kinds[0]->id(), "scale.x", curve));
    BOOST_REQUIRE(scene->curve(kinds[1]->id(), "lens.fov", curve));
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    // a curve belongs to the scene rather than its item, so a changed key writes the curve's
    // row and no item's
    curve.set(9.0F, 1.0F);
    BOOST_REQUIRE(scene->curve(kinds[0]->id(), "scale.x", curve));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().rows, 0U);
    BOOST_CHECK_EQUAL(store.written().curves, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count FROM curves WHERE property = 'scale.x'"), 2);

    // and a curve taken away deletes its row, as does removing the item that had one
    BOOST_REQUIRE(scene->curve(kinds[0]->id(), "scale.x", v3d::animation::Curve()));
    scene->remove(kinds[1]->id());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(store.written().curves, 2U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM curves"), 0);
}

BOOST_AUTO_TEST_CASE(store_reads_then_writes_only_the_changes_test) {
    const Scratch scratch("read_then_write");
    {
        v3d::editor::store::Scene first(logger());
        BOOST_REQUIRE(first.write(scratch.path(), *everyKind()).has_value());
    }

    // a store that read a document remembers it, so its next save writes only what changed
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    v3d::editor::scene::item::as<v3d::editor::scene::item::Light>(scene.items()[2])->emission({ .intensity = 3.0F });
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
}

BOOST_AUTO_TEST_CASE(store_a_name_made_unique_on_read_is_written_test) {
    const Scratch scratch("unique_on_read");
    {
        // two items of one name, as an item renamed in place holds until its edit ends
        v3d::editor::scene::Scene scene;
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> first = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> second = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
        first->name("Cube");
        second->name("Box");
        scene.add(first);
        scene.add(second);
        second->name("Cube");
        v3d::editor::store::Scene writer(logger());
        BOOST_REQUIRE(writer.write(scratch.path(), scene).has_value());
    }

    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE_EQUAL(scene.items().size(), 2U);
    BOOST_CHECK_EQUAL(scene.items()[1]->name(), "Cube.001");
    // the first gives its name up, so the second would take it back from a row the read left
    scene.items()[0]->name("Ball");
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());

    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_REQUIRE_EQUAL(read.items().size(), 2U);
    BOOST_CHECK_EQUAL(read.items()[0]->name(), "Ball");
    BOOST_CHECK_EQUAL(read.items()[1]->name(), "Cube.001");
}

BOOST_AUTO_TEST_CASE(store_writes_another_document_whole_test) {
    const Scratch first("whole_first");
    const Scratch second("whole_second");
    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    BOOST_REQUIRE(store.write(first.path(), *scene).has_value());

    // a document the store has not written or read is written whole, as Save As does, and
    // becomes the one it remembers
    BOOST_REQUIRE(store.write(second.path(), *scene).has_value());
    BOOST_CHECK(store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 4U);
    BOOST_REQUIRE(store.write(second.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);

    // and one another store wrote is written whole, rather than merged into
    v3d::editor::store::Scene other(logger());
    v3d::editor::scene::Scene small;
    small.add(item(v3d::brep::plane()));
    BOOST_REQUIRE(other.write(first.path(), small).has_value());
    BOOST_REQUIRE(store.write(second.path(), *scene).has_value());
    BOOST_REQUIRE(other.write(first.path(), small).has_value());
    BOOST_CHECK(!other.written().whole);
    BOOST_REQUIRE(store.write(first.path(), *scene).has_value());
    BOOST_CHECK(store.written().whole);
    BOOST_CHECK_EQUAL(query(first, "SELECT count(*) FROM items"), 4);
}

BOOST_AUTO_TEST_CASE(store_failed_write_is_followed_by_a_whole_one_test) {
    const Scratch scratch("after_failure");
    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = everyKind();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    // a write that fails leaves the document as the last save left it, and the store forgets
    // what it remembered of it
    alter(scratch, "CREATE TRIGGER refuse BEFORE UPDATE ON items BEGIN SELECT RAISE(ABORT, 'refused'); END;");
    scene->remove(scene->items()[0]->id());
    BOOST_CHECK(!store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items"), 4);

    alter(scratch, "DROP TRIGGER refuse");
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(store.written().whole);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items"), 3);
}

};  // namespace
};  // namespace v3d::editor::store::scenes
