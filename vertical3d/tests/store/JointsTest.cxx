/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scenes.h"

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::scenes {
namespace {

/**
 * Save a chain of joints, one of them posed and keyed, and read it back as it was. A change to a
 * joint's rest rewrites its row alone.
 **/
BOOST_AUTO_TEST_CASE(store_saves_joints_test) {
    const Scratch scratch("joints");
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Joint> hip = boost::make_shared<v3d::editor::scene::item::Joint>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> knee = boost::make_shared<v3d::editor::scene::item::Joint>();
    hip->name("Hip");
    knee->name("Knee");
    knee->rest({ .position = glm::vec3(0.1F, -1.25F, 0.0F), .rotation = glm::angleAxis(0.7F, glm::vec3(0.0F, 0.6F, 0.8F)), .scale = glm::vec3(1.0F, 2.0F, 0.3F) });
    knee->length(0.7F);
    knee->axis(v3d::editor::scene::item::Joint::Axis::MinusY);
    knee->placement({ .position = glm::vec3(0.0F, 0.5F, 0.0F), .rotation = glm::angleAxis(0.3F, glm::vec3(1.0F, 0.0F, 0.0F)) });
    knee->order(v3d::editor::scene::item::Item::Order::ZXY);
    scene.add(hip);
    scene.add(knee);
    BOOST_REQUIRE(scene.parent(knee->id(), hip->id()));
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(9.0F, 45.0F);
    BOOST_REQUIRE(scene.curve(knee->id(), "rotation.x", curve));

    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM items WHERE kind = 'joint'"), 2);
    v3d::editor::scene::Scene read;
    v3d::editor::store::Scene reader(logger());
    const auto kept = [&]() {
        BOOST_REQUIRE(reader.read(scratch.path(), &read).has_value());
        BOOST_REQUIRE_EQUAL(read.count(), 2U);
        same(scene.items()[0], read.items()[0]);
        same(scene.items()[1], read.items()[1]);
        BOOST_CHECK(read.parent(read.items()[1]->id()) == read.items()[0]);
        BOOST_CHECK(read.curves(read.items()[1]->id()).at("rotation.x") == curve);
        BOOST_CHECK(read.evaluate(9.0F).placed(read.items()[1]->id()).world == scene.evaluate(9.0F).placed(knee->id()).world);
    };
    kept();

    knee->rest({ .position = glm::vec3(3.0F) });
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().rows, 1U);
    kept();

    // a rest no joint can have is refused with its document
    alter(scratch, "UPDATE items SET payload = json_set(payload, '$.rest_scale', json('[1, 0, 1]')) WHERE name = 'Knee'");
    BOOST_CHECK(!reader.read(scratch.path(), &read).has_value());
}

};  // namespace
};  // namespace v3d::editor::store::scenes
