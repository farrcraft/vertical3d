/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::scenes {
namespace {

using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Interpolation;
using v3d::editor::scene::item::lattice::Lattice;

/**
 * A cube, item 1, that bends by a lattice, item 2, with two points moved and one of them keyed.
 **/
boost::shared_ptr<v3d::editor::scene::Scene> bent() {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = item(v3d::brep::cube());
    const boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
    Cage cage({ 2, 3, 4 }, Interpolation::Trilinear);
    cage.offset(0, glm::vec3(0.1F, -0.2F, 0.3F));
    cage.offset(23, glm::vec3(0.5F, 0.0F, 0.0F));
    lattice->cage(cage);
    lattice->scale(glm::vec3(1.5F));
    scene->add(cube);
    scene->add(lattice);
    v3d::editor::scene::deform::Stack stack;
    stack.add({ .id = 10, .name = "Bend", .kind = scene->kinds().named("lattice"), .item = lattice->documentId() });
    scene->nextDocumentId(11);
    BOOST_REQUIRE(scene->deformers(cube->id(), stack));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(9.0F, 0.5F);
    BOOST_REQUIRE(scene->curve(lattice->id(), "point.23.y", curve));
    return scene;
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

BOOST_AUTO_TEST_SUITE(store_lattices_test)

/**
 * A lattice is saved with its points, their curves and the deformer that names it, and the mesh
 * bends as it did when it is read. A moved point rewrites the lattice's row alone.
 **/
BOOST_AUTO_TEST_CASE(a_lattice_and_what_bends_by_it_are_saved) {
    const Scratch scratch("lattices");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = bent();
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());

    const auto same = [&]() {
        v3d::editor::scene::Scene read;
        v3d::editor::store::Scene reader(logger());
        const std::expected<void, v3d::type::Failure> done = reader.read(scratch.path(), &read);
        BOOST_REQUIRE_MESSAGE(done.has_value(), (done ? std::string() : done.error().reason));
        BOOST_REQUIRE_EQUAL(read.count(), 2U);
        scenes::same(scene->items()[1], read.items()[1]);
        BOOST_CHECK(scene->curves(scene->items()[1]->id()) == read.curves(read.items()[1]->id()));
        BOOST_REQUIRE_EQUAL(read.mesh(read.items()[0]->id())->deformers().deformers().size(), 1U);
        BOOST_CHECK_EQUAL(read.mesh(read.items()[0]->id())->deformers().deformers()[0].item,
            scene->mesh(scene->items()[0]->id())->deformers().deformers()[0].item);
        const auto shown = [](const v3d::editor::scene::Scene& of) {
            return v3d::editor::scene::deform::pointsOf(*of.evaluate(9.0F).shape(*of.mesh(of.items()[0]->id())).geometry);
        };
        BOOST_CHECK(shown(*scene) == shown(read));
    };
    same();

    const boost::shared_ptr<Lattice> lattice = v3d::editor::scene::item::as<Lattice>(scene->items()[1]);
    Cage cage = lattice->cage();
    cage.offset(5, glm::vec3(1.0F));
    lattice->cage(cage);
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    same();

    // a deformer with no lattice is saved as that
    v3d::editor::scene::deform::Stack stack = scene->mesh(scene->items()[0]->id())->deformers();
    stack.refer(10, 0);
    BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    same();
}

/**
 * A lattice this build cannot read as it was saved is refused, and so is a deformer that names an
 * item it cannot bend by.
 **/
BOOST_AUTO_TEST_CASE(a_damaged_lattice_is_refused) {
    const auto payload = [](const std::string& table, int id, const std::string& change) {
        return "UPDATE " + table + " SET payload = " + change + " WHERE id = " + std::to_string(id);
    };
    struct Damage final {
        std::string said;
        std::string sql;
    };
    const std::vector<Damage> damages = {
        { "item 2", payload("items", 2, "json_remove(payload, '$.counts')") },
        { "item 2", payload("items", 2, "json_set(payload, '$.counts[0]', 1)") },
        { "item 2", payload("items", 2, "json_set(payload, '$.counts[0]', 3)") },
        { "item 2", payload("items", 2, "json_set(payload, '$.interpolation', 'cubic')") },
        { "item 2", payload("items", 2, "json_set(payload, '$.offsets', 'none')") },
        { "item 2", payload("items", 2, "json_set(payload, '$.bias', 1)") },
        { "point.24.x", "UPDATE curves SET property = 'point.24.x'" },
        { "has no item", payload("deformers", 10, "json_remove(payload, '$.item')") },
        { "the item it bends by is not an id", payload("deformers", 10, "json_set(payload, '$.item', 'two')") },
        { "the item it bends by is not one of the document's of the kind it reads", payload("deformers", 10, "json_set(payload, '$.item', 1)") },
        { "the item it bends by is not one of the document's of the kind it reads", payload("deformers", 10, "json_set(payload, '$.item', 9)") } };
    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.sql) {
            const Scratch scratch("lattice_damaged");
            BOOST_REQUIRE(store.write(scratch.path(), *bent()).has_value());
            BOOST_REQUIRE_EQUAL(refusal(scratch), "");
            alter(scratch, damage.sql);
            const std::string said = refusal(scratch);
            BOOST_CHECK_MESSAGE(said.find(damage.said) != std::string::npos, said);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::editor::store::scenes
