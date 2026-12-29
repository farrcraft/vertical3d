/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Primitives.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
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

namespace deform = v3d::editor::scene::deform;

/**
 * A mesh, which is item 1, with two targets, a held shape, and blend shapes of ids 2 and 3. The
 * first is keyed.
 **/
boost::shared_ptr<v3d::editor::scene::Scene> blended() {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::brep::BRep> plane = v3d::brep::plane();
    // no number of these is one a decimal writes exactly
    BOOST_REQUIRE(deform::addTarget(plane.get(), "Smile", { glm::vec3(0.1F, -1.7F, 1e-7F), {}, {}, glm::vec3(1234.567F, 0.3F, 0.0F) }).has_value());
    BOOST_REQUIRE(deform::addTarget(plane.get(), "Brow up, left", { {}, glm::vec3(0.7F), {}, {} }).has_value());
    BOOST_REQUIRE(deform::holdShape(plane.get()).has_value());
    scene->add(item(plane));
    deform::Stack stack;
    stack.add({ .id = 2, .name = "Smile", .kind = scene->kinds().named("blendshape"), .numbers = { { "weight", 0.3F } }, .target = "Smile" });
    stack.add({ .id = 3, .name = "Brow", .kind = scene->kinds().named("blendshape"), .numbers = { { "weight", -2.1F } }, .target = "Brow up, left" });
    scene->nextDocumentId(4);
    BOOST_REQUIRE(scene->deformers(scene->items()[0]->id(), stack));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.1F);
    curve.set(9.0F, 0.9F);
    scene->curve(scene->items()[0]->id(), "deformer.2.weight", curve);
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

/**
 * Blend shapes, their targets, their curves and a held shape read back as they were, to the last
 * bit, and the mesh shows the same at a frame.
 **/
BOOST_AUTO_TEST_CASE(store_saves_blend_shapes_test) {
    const Scratch scratch("blends");
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = blended();
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());

    const v3d::editor::scene::item::Mesh& was = *scene->mesh(scene->items()[0]->id());
    const v3d::editor::scene::item::Mesh& is = *read.mesh(read.items().at(0)->id());
    BOOST_CHECK(is.geometry()->attributes() == was.geometry()->attributes());
    BOOST_REQUIRE_EQUAL(is.deformers().deformers().size(), 2U);
    BOOST_CHECK_EQUAL(is.deformers().deformers()[0].target, "Smile");
    BOOST_CHECK_EQUAL(is.deformers().deformers()[1].target, "Brow up, left");
    BOOST_CHECK(is.deformers().numbers() == was.deformers().numbers());
    BOOST_CHECK(deform::pointsOf(*read.evaluate(4.0F).shape(is).geometry) == deform::pointsOf(*scene->evaluate(4.0F).shape(was).geometry));
    BOOST_CHECK(deform::pointsOf(*read.evaluate(4.0F).shape(is).geometry) != deform::pointsOf(*is.geometry()));

    // a blend shape given another target writes its item's row again, and no geometry
    deform::Stack stack = was.deformers();
    BOOST_REQUIRE(stack.aim(3, ""));
    BOOST_REQUIRE(scene->deformers(was.id(), stack));
    BOOST_REQUIRE(store.write(scratch.path(), *scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    BOOST_CHECK_EQUAL(store.written().geometries, 0U);
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_CHECK_EQUAL(read.mesh(read.items().at(0)->id())->deformers().deformers()[1].target, "");
}

/**
 * A blend shape whose target is not a name, or is not one its mesh has, is refused.
 **/
BOOST_AUTO_TEST_CASE(store_refuses_a_damaged_blend_shape_test) {
    struct Damage final {
        const char* said;
        const char* sql;
    };
    const std::vector<Damage> damages = {
        { "deformer 2 of item 1: its payload has no target", "json_remove(payload, '$.target')" },
        { "its target is not a name", "json_set(payload, '$.target', 1)" },
        { "its mesh has no blend shape target called Frown", "json_set(payload, '$.target', 'Frown')" },
        { "one of its numbers is out of range", "json_set(payload, '$.numbers.weight', 11)" },
    };
    v3d::editor::store::Scene store(logger());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.sql) {
            const Scratch scratch("blend_damaged");
            BOOST_REQUIRE(store.write(scratch.path(), *blended()).has_value());
            BOOST_REQUIRE_EQUAL(refusal(scratch), "");
            alter(scratch, std::string("UPDATE deformers SET payload = ") + damage.sql + " WHERE id = 2");
            const std::string said = refusal(scratch);
            BOOST_CHECK_MESSAGE(said.find(damage.said) != std::string::npos, said);
        }
    }
}

};  // namespace
};  // namespace v3d::editor::store::scenes
