/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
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
#include <glm/vec3.hpp>

namespace v3d::editor::store::scenes {
namespace {

using v3d::editor::scene::deform::Deformer;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::deform::wrap::Binding;

/** Bind the first mesh of a scene to the second. **/
void bind(const boost::shared_ptr<v3d::editor::scene::Scene>& scene) {
    const command::Deform::Made made = command::Deform::bind({ .scene = scene, .mesh = scene->mesh(scene->items()[0]->id()) },
        scene->mesh(scene->items()[1]->id()));
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    (*made)->redo();
}

/**
 * A plane, item 1, bound by deformer 10 to a cube, item 2, that has moved since.
 **/
boost::shared_ptr<v3d::editor::scene::Scene> wrapped() {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    scene->add(item(v3d::brep::plane()));
    scene->add(item(v3d::brep::cube()));
    scene->nextDocumentId(10);
    bind(scene);
    scene->items()[1]->translation(glm::vec3(0.0F, 0.5F, 0.0F));
    return scene;
}

const Deformer& wrapOf(const v3d::editor::scene::Scene& scene) {
    return scene.mesh(scene.items()[0]->id())->deformers().deformers().at(0);
}

/**
 * Why a document is refused, or nothing when it is read.
 **/
std::string refusal(const Scratch& scratch) {
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
    return read ? std::string() : read.error().reason;
}

/** Check that a document reads as a scene: with the same wrap, and the same points shown. **/
void readsAs(const Scratch& scratch, const v3d::editor::scene::Scene& scene) {
    BOOST_REQUIRE_EQUAL(refusal(scratch), "");
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    const Deformer& expected = wrapOf(scene);
    const Deformer& actual = wrapOf(read);
    BOOST_CHECK_EQUAL(actual.item, expected.item);
    BOOST_REQUIRE_EQUAL(static_cast<bool>(actual.binding), static_cast<bool>(expected.binding));
    BOOST_CHECK(!expected.binding || *actual.binding == *expected.binding);
    const auto shown = [](const v3d::editor::scene::Scene& of) {
        return v3d::editor::scene::deform::pointsOf(*of.evaluate().shape(*of.mesh(of.items()[0]->id())).geometry);
    };
    BOOST_CHECK(shown(scene) == shown(read));
}

BOOST_AUTO_TEST_SUITE(store_wraps_test)

/**
 * A wrap is saved with what binds it, and one bound again rewrites its mesh's row alone. A wrap
 * that is not bound, or that does not fit, is saved as that.
 **/
BOOST_AUTO_TEST_CASE(a_wrap_is_saved_with_its_binding) {
    const Scratch scratch("wraps");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = wrapped();
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformer_buffers"), 2);
    readsAs(scratch, *scene);

    const Binding before = *wrapOf(*scene).binding;
    bind(scene);
    BOOST_REQUIRE(!(*wrapOf(*scene).binding == before));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformer_buffers"), 2);
    readsAs(scratch, *scene);

    const boost::shared_ptr<Binding> other = boost::make_shared<Binding>(*wrapOf(*scene).binding);
    other->surface += 1;
    for (const boost::shared_ptr<const Binding>& binding : { boost::shared_ptr<const Binding>(other), boost::shared_ptr<const Binding>() }) {
        Stack stack = scene->mesh(scene->items()[0]->id())->deformers();
        BOOST_REQUIRE(stack.bind(wrapOf(*scene).id, binding));
        BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
        BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
        readsAs(scratch, *scene);
    }
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformer_buffers"), 0);
}

/**
 * A binding this build cannot read as it was saved is refused, with a reason that says what is
 * wrong with it.
 **/
BOOST_AUTO_TEST_CASE(a_damaged_binding_is_refused) {
    const auto payload = [](const std::string& change) { return "UPDATE deformers SET payload = " + change; };
    struct Damage final {
        std::string said;
        std::string sql;
    };
    const std::vector<Damage> damages = {
        { "has no binding", payload("json_remove(payload, '$.binding')") },
        { "it has blobs and is not bound", payload("json_set(payload, '$.binding', NULL)") },
        { "its binding is not an object", payload("json_set(payload, '$.binding', 3)") },
        { "has no mirrored", payload("json_remove(payload, '$.binding.mirrored')") },
        { "16 hexadecimal digits", payload("json_set(payload, '$.binding.mesh', 'abc')") },
        { "16 hexadecimal digits", payload("json_set(payload, '$.binding.surface', 'zzzzzzzzzzzzzzzz')") },
        { "16 hexadecimal digits", payload("json_set(payload, '$.binding.mirrored', 1)") },
        { "its blobs are not a rest and its places", "DELETE FROM deformer_buffers WHERE role = 'rest'" },
        { "its blobs are not a rest and its places", "INSERT INTO deformer_buffers VALUES (10, 'extra', 0, x'')" },
        { "rest", "UPDATE deformer_buffers SET count = count + 1 WHERE role = 'rest'" },
        { "places", "UPDATE deformer_buffers SET count = count - 1 WHERE role = 'places'" },
        { "a vertex of its rest is not finite",
            "UPDATE deformer_buffers SET data = unhex('0000C07F' || hex(substr(data, 5))) WHERE role = 'rest'" },
        { "on a vertex its rest does not have",
            "UPDATE deformer_buffers SET data = unhex('FF000000' || hex(substr(data, 5))) WHERE role = 'places'" },
        { "is not from 0 to 1",
            "UPDATE deformer_buffers SET data = unhex(hex(substr(data, 1, 12)) || '0000C07F' || hex(substr(data, 17))) WHERE role = 'places'" },
        { "it has a blob, which its kind does not write",
            "UPDATE deformers SET kind = 'lattice', payload = json_object('numbers', json('{}'), 'item', 0)" } };
    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.sql) {
            const Scratch scratch("wrap_damaged");
            BOOST_REQUIRE(store.write(scratch.path(), *wrapped()).has_value());
            alter(scratch, damage.sql);
            const std::string said = refusal(scratch);
            BOOST_CHECK_MESSAGE(said.find(damage.said) != std::string::npos, said);
        }
    }
}

/**
 * A document of version 9 has no table of the deformers' blobs, and reads as it did, its deformers
 * included. Its first write adds the table and can save a wrap.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_migrates_version_9_test) {
    const Scratch scratch("version_9");
    const boost::shared_ptr<v3d::editor::scene::Scene> written = everyKind();
    v3d::editor::test::deformable(written.get());
    written->nextDocumentId(21);
    BOOST_REQUIRE(written->deformers(written->items()[0]->id(), v3d::editor::test::offset(20, 2.0F)));
    BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), *written).has_value());
    alter(scratch, "DROP TABLE constraints; DROP TABLE deformer_buffers; PRAGMA user_version = 9");

    v3d::editor::store::Scene store(logger());
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    v3d::editor::test::deformable(scene.get());
    BOOST_REQUIRE(store.read(scratch.path(), scene.get()).has_value());
    BOOST_REQUIRE_EQUAL(scene->count(), written->count());
    for (std::size_t index = 0; index < scene->count(); index++) {
        same(written->items()[index], scene->items()[index]);
    }
    BOOST_REQUIRE_EQUAL(scene->mesh(scene->items()[0]->id())->deformers().deformers().size(), 1U);
    BOOST_CHECK(wrapOf(*scene).numbers == wrapOf(*written).numbers);
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), 9);

    const command::Deform::Made made = command::Deform::bind({ .scene = scene, .mesh = scene->mesh(scene->items()[3]->id()) },
        scene->mesh(scene->items()[0]->id()));
    BOOST_REQUIRE(made.has_value());
    (*made)->redo();
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM deformer_buffers"), 2);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::editor::store::scenes
