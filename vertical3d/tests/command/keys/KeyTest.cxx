/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/animation/Curve.h>
#include <vertical3d/src/command/Key.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace {

boost::shared_ptr<v3d::editor::scene::item::Mesh> emptyMesh() {
    return boost::make_shared<v3d::editor::scene::item::Mesh>(boost::make_shared<v3d::brep::BRep>());
}

/**
 * Move the scene to a frame, as the timeline's transport does.
 **/
void goTo(v3d::editor::scene::Scene* scene, int frame) {
    scene->frame(frame);
}

/**
 * Where an item is shown at the scene's current frame.
 **/
glm::vec3 shown(const v3d::editor::scene::Scene& scene, const v3d::editor::scene::item::Item& item) {
    return scene.evaluate().pose(item).placement.position;
}

/**
 * How an item is turned at the scene's current frame.
 **/
glm::quat turned(const v3d::editor::scene::Scene& scene, const v3d::editor::scene::item::Item& item) {
    return scene.evaluate().pose(item).placement.rotation;
}

/**
 * Whether two rotations turn things the same way. A quaternion and its negation do.
 **/
bool sameTurn(const glm::quat& first, const glm::quat& second) {
    return std::abs(glm::dot(glm::normalize(first), glm::normalize(second))) > 0.9999F;
}

/**
 * Key the items at the scene's frame, as Set Key does.
 **/
void key(const boost::shared_ptr<v3d::editor::scene::Scene>& scene, const v3d::editor::scene::Items& items) {
    v3d::editor::command::Key command(scene, v3d::editor::command::Key::every(items), static_cast<float>(scene->timeline().frame));
    command.redo();
}

BOOST_AUTO_TEST_CASE(key_nothing_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();

    // there is nothing to key in an empty set, or in items the scene does not hold
    const v3d::editor::command::Key none(scene, {}, 1.0F);
    BOOST_CHECK(none.empty());
    BOOST_CHECK(v3d::editor::command::Key(scene, v3d::editor::command::Key::every({ emptyMesh() }), 1.0F).empty());
    BOOST_CHECK_EQUAL(none.name(), "set key");
}

BOOST_AUTO_TEST_CASE(key_sets_and_undoes_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    mesh->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    scene->add(mesh);

    // a key is set on every property the item declares, at the frame, with the item's value
    v3d::editor::command::Key command(scene, v3d::editor::command::Key::every({ mesh }), 10.0F);
    BOOST_CHECK(!command.empty());
    command.redo();
    const v3d::editor::scene::Curves curves = scene->curves(mesh->id());
    BOOST_REQUIRE_EQUAL(curves.size(), v3d::editor::scene::properties(v3d::editor::scene::item::Item::Kind::Mesh).size());
    BOOST_REQUIRE_EQUAL(curves.at("translation.y").keys().size(), 1U);
    BOOST_CHECK_EQUAL(curves.at("translation.y").keys()[0].frame, 10.0F);
    BOOST_CHECK_EQUAL(curves.at("translation.y").keys()[0].value, 2.0F);
    BOOST_CHECK_EQUAL(curves.at("scale.x").keys()[0].value, 1.0F);

    // undo takes the curves away, and redo brings them back
    command.undo();
    BOOST_CHECK(scene->curves(mesh->id()).empty());
    command.redo();
    BOOST_CHECK(scene->curves(mesh->id()) == curves);
}

BOOST_AUTO_TEST_CASE(key_takes_the_new_key_interpolation_test) {
    using Interpolation = v3d::animation::Curve::Interpolation;
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    scene->add(mesh);
    BOOST_CHECK(scene->keying() == Interpolation::Bezier);

    // a key made under each setting takes it, on every curve
    float frame = 1.0F;
    for (const Interpolation each : { Interpolation::Step, Interpolation::Linear, Interpolation::Bezier }) {
        scene->keying(each);
        v3d::editor::command::Key command(scene, v3d::editor::command::Key::every({ mesh }), frame);
        command.redo();
        for (const auto& [path, curve] : scene->curves(mesh->id())) {
            BOOST_TEST_CONTEXT(path) {
                BOOST_CHECK(curve.keys().back().frame == frame);
                BOOST_CHECK(curve.keys().back().interpolation == each);
            }
        }
        frame += 10.0F;
    }

    // a key set again on a frame keeps its own, whatever the setting
    scene->keying(Interpolation::Linear);
    mesh->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    v3d::editor::command::Key again(scene, { { .item = mesh, .paths = { "translation.x" } } }, 1.0F);
    again.redo();
    const v3d::animation::Curve::Key kept = scene->curves(mesh->id()).at("translation.x").keys()[0];
    BOOST_CHECK_EQUAL(kept.value, 4.0F);
    BOOST_CHECK(kept.interpolation == Interpolation::Step);

    // a scene cleared, as a document is opened, keeps the setting
    scene->clear();
    BOOST_CHECK(scene->keying() == Interpolation::Linear);
}

BOOST_AUTO_TEST_CASE(key_named_paths_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    mesh->translation(glm::vec3(1.0F, 2.0F, 3.0F));
    scene->add(mesh);

    // a target keys only the paths it names, and a path its kind does not declare is skipped
    v3d::editor::command::Key command(scene, { { .item = mesh, .paths = { "translation.y", "lens.fov" } } }, 4.0F);
    command.redo();
    const v3d::editor::scene::Curves curves = scene->curves(mesh->id());
    BOOST_REQUIRE_EQUAL(curves.size(), 1U);
    BOOST_CHECK_EQUAL(curves.at("translation.y").keys()[0].value, 2.0F);

    // a target that names nothing keys nothing
    BOOST_CHECK(v3d::editor::command::Key(scene, { { .item = mesh } }, 4.0F).empty());
}

BOOST_AUTO_TEST_CASE(key_plays_back_between_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> still = emptyMesh();
    scene->add(mesh);
    scene->add(still);
    still->translation(glm::vec3(5.0F, 0.0F, 0.0F));

    goTo(scene.get(), 1);
    key(scene, { mesh });
    goTo(scene.get(), 21);
    mesh->translation(glm::vec3(10.0F, 0.0F, 0.0F));
    key(scene, { mesh });

    // the frames between the keys ease from one to the other, and an item with no curves
    // keeps its place. The item keeps the value it was given
    goTo(scene.get(), 11);
    BOOST_CHECK_SMALL(shown(*scene, *mesh).x - 5.0F, 0.0001F);
    BOOST_CHECK(shown(*scene, *still) == glm::vec3(5.0F, 0.0F, 0.0F));
    goTo(scene.get(), 1);
    BOOST_CHECK_EQUAL(shown(*scene, *mesh).x, 0.0F);
    BOOST_CHECK_EQUAL(mesh->translation().x, 10.0F);

    // an edit shows until the frame is set again, and a key at the frame keeps it
    mesh->translation(glm::vec3(3.0F, 0.0F, 0.0F));
    BOOST_CHECK_EQUAL(shown(*scene, *mesh).x, 3.0F);
    goTo(scene.get(), 1);
    BOOST_CHECK_EQUAL(shown(*scene, *mesh).x, 0.0F);
    mesh->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    v3d::editor::command::Key change(scene, v3d::editor::command::Key::every({ mesh }), 1.0F);
    change.redo();
    goTo(scene.get(), 21);
    goTo(scene.get(), 1);
    BOOST_CHECK_EQUAL(shown(*scene, *mesh).x, 4.0F);

    // undoing the key shows the curves as they were
    change.undo();
    BOOST_CHECK_EQUAL(shown(*scene, *mesh).x, 0.0F);
    BOOST_CHECK_EQUAL(scene->keyedFrames({ mesh }).size(), 2U);
}

BOOST_AUTO_TEST_CASE(key_rotation_keeps_turning_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
    scene->add(mesh);
    mesh->rotation(v3d::editor::scene::fromEuler(glm::vec3(0.0F, 0.0F, 170.0F), v3d::editor::scene::item::Item::Order::XYZ));
    goTo(scene.get(), 1);
    key(scene, { mesh });

    // twenty degrees further on is 190, not the -170 the same rotation is closest to zero
    goTo(scene.get(), 10);
    mesh->rotation(v3d::editor::scene::fromEuler(glm::vec3(0.0F, 0.0F, 190.0F), v3d::editor::scene::item::Item::Order::XYZ));
    key(scene, { mesh });
    const v3d::editor::scene::Curves curves = scene->curves(mesh->id());
    BOOST_REQUIRE_EQUAL(curves.at("rotation.z").keys().size(), 2U);
    BOOST_CHECK_SMALL(curves.at("rotation.z").keys()[1].value - 190.0F, 0.01F);
    BOOST_CHECK_SMALL(curves.at("rotation.x").keys()[1].value, 0.01F);
}

/**
 * An item keyed in each order holds its rotation on each key, and turns between them through the
 * angles of its own order.
 **/
BOOST_AUTO_TEST_CASE(key_rotation_in_each_order_test) {
    using Order = v3d::editor::scene::item::Item::Order;
    const glm::vec3 from(20.0F, -50.0F, 70.0F);
    const glm::vec3 to(-40.0F, 30.0F, 110.0F);
    for (const Order order : { Order::XYZ, Order::XZY, Order::YXZ, Order::YZX, Order::ZXY, Order::ZYX }) {
        BOOST_TEST_CONTEXT("order " << static_cast<int>(order)) {
            const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
            const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = emptyMesh();
            mesh->order(order);
            scene->add(mesh);
            const glm::quat first = v3d::editor::scene::fromEuler(from, order);
            const glm::quat last = v3d::editor::scene::fromEuler(to, order);
            mesh->rotation(first);
            goTo(scene.get(), 1);
            key(scene, { mesh });
            goTo(scene.get(), 21);
            mesh->rotation(last);
            key(scene, { mesh });

            // each key holds the angles the rotation was given in
            const v3d::editor::scene::Curves curves = scene->curves(mesh->id());
            BOOST_REQUIRE_EQUAL(curves.at("rotation.y").keys().size(), 2U);
            BOOST_CHECK_SMALL(curves.at("rotation.x").keys()[0].value - from.x, 0.01F);
            BOOST_CHECK_SMALL(curves.at("rotation.y").keys()[1].value - to.y, 0.01F);

            // the evaluation turns the item back to each keyed rotation, and halfway between
            // them to the angles halfway between
            goTo(scene.get(), 1);
            BOOST_CHECK(sameTurn(turned(*scene, *mesh), first));
            goTo(scene.get(), 21);
            BOOST_CHECK(sameTurn(turned(*scene, *mesh), last));
            goTo(scene.get(), 11);
            BOOST_CHECK(sameTurn(turned(*scene, *mesh), v3d::editor::scene::fromEuler((from + to) / 2.0F, order)));
        }
    }
}

BOOST_AUTO_TEST_CASE(key_lens_test) {
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = boost::make_shared<v3d::editor::scene::Scene>();
    const boost::shared_ptr<v3d::editor::scene::item::Camera> camera = boost::make_shared<v3d::editor::scene::item::Camera>();
    scene->add(camera);
    camera->lens({ .fov = 30.0F });
    goTo(scene.get(), 1);
    key(scene, { camera });
    goTo(scene.get(), 5);
    camera->lens({ .fov = 50.0F });
    key(scene, { camera });

    // a lens is keyed as any other property, and zooms between its keys
    goTo(scene.get(), 3);
    BOOST_CHECK_SMALL(scene->evaluate().pose(*camera).lens.fov - 40.0F, 0.0001F);
    BOOST_CHECK_EQUAL(scene->curves(camera->id()).at("lens.fov").keys().size(), 2U);
}

};  // namespace
