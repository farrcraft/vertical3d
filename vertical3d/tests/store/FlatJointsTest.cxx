/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scenes.h"

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>

#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::store::scenes {
namespace {

namespace flat = v3d::editor::scene::item::flat;

/**
 * Save two 2D joints, one of them posed and keyed, and read them back as they were. A field no 2D
 * joint can hold is refused with its document.
 **/
BOOST_AUTO_TEST_CASE(store_saves_flat_joints_test) {
    const Scratch scratch("flat_joints");
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<flat::Joint> root = boost::make_shared<flat::Joint>();
    const boost::shared_ptr<flat::Joint> arm = boost::make_shared<flat::Joint>();
    root->name("Root");
    arm->name("Arm");
    arm->pose({ .own = { .translation = glm::vec2(0.5F, 1.0F), .rotation = 725.0F, .scale = glm::vec2(1.0F, -2.0F), .shear = glm::vec2(3.0F, 0.0F) },
        .rest = { .translation = glm::vec2(0.1F, -1.25F), .rotation = 200.0F, .scale = glm::vec2(2.0F, 0.3F), .shear = glm::vec2(0.0F, 15.0F) },
        .inherit = flat::Inherit::NoScaleOrReflection });
    arm->length(0.7F);
    arm->givenName("arm_l");
    scene.add(root);
    scene.add(arm);
    BOOST_REQUIRE(scene.parent(arm->id(), root->id()));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(9.0F, 1080.0F);
    BOOST_REQUIRE(scene.curve(arm->id(), "rotation", curve));

    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE kind = 'joint2d'"), 2);
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    const auto kept = [&]() {
        BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
        BOOST_REQUIRE_EQUAL(read.count(), 2U);
        same(scene.items()[0], read.items()[0]);
        same(scene.items()[1], read.items()[1]);
        BOOST_CHECK(read.curves(read.items()[1]->id()).at("rotation") == curve);
        BOOST_CHECK(read.evaluate(6.0F).placed(read.items()[1]->id()).world == scene.evaluate(6.0F).placed(arm->id()).world);
    };
    kept();

    flat::Pose pose = arm->pose();
    pose.inherit = flat::Inherit::Normal;
    arm->pose(pose);
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    kept();

    for (const std::string wrong : { "'$.rest_scale', json('[1, 0]')", "'$.inherit', 'all'", "'$.length', -1", "'$.rotation', 'half'", "'$.rig_name', 3",
        "'$.rest_shear', json('[1]')", "'$.depth', 1" }) {
        BOOST_TEST_CONTEXT(wrong) {
            BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->write(scratch.path(), scene).has_value());
            alter(scratch, "UPDATE items SET payload = json_set(payload, " + wrong + ") WHERE name = 'Arm'");
            BOOST_CHECK(!reader.read(scratch.path(), &read).has_value());
        }
    }
}

/**
 * A document whose joints share a name in one figure is read with a name for each, and the next
 * write saves it.
 **/
BOOST_AUTO_TEST_CASE(store_reads_one_name_for_each_joint_of_a_figure) {
    const Scratch scratch("flat_joint_names");
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<flat::Joint> root = boost::make_shared<flat::Joint>();
    const boost::shared_ptr<flat::Joint> arm = boost::make_shared<flat::Joint>();
    root->name("root");
    arm->name("arm");
    arm->givenName("root");
    scene.add(root);
    scene.add(arm);
    BOOST_REQUIRE(scene.parent(arm->id(), root->id()));
    const boost::shared_ptr<flat::Figure> figure = boost::make_shared<flat::Figure>();
    scene.add(figure);
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());

    // joints in no figure can share one
    {
        v3d::editor::scene::Scene loose;
        BOOST_REQUIRE(boost::make_shared<v3d::editor::store::Scene>(logger())->read(scratch.path(), &loose).has_value());
        BOOST_CHECK_EQUAL(v3d::editor::scene::item::as<flat::Joint>(loose.named("arm"))->rigName(), "root");
    }
    BOOST_REQUIRE(scene.parent(root->id(), figure->id()));
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());

    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
    BOOST_CHECK_EQUAL(v3d::editor::scene::item::as<flat::Joint>(read.named("root"))->rigName(), "root");
    BOOST_CHECK_EQUAL(v3d::editor::scene::item::as<flat::Joint>(read.named("arm"))->rigName(), "root.001");
    BOOST_REQUIRE(reader.write(scratch.path(), read).has_value());
    BOOST_CHECK_EQUAL(reader.written().rows, 1U);
}

};  // namespace
};  // namespace v3d::editor::store::scenes
