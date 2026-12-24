/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Primitives.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <expected>
#include <map>
#include <string>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::command::Placing;
using Order = v3d::editor::scene::item::Item::Order;

/**
 * A scene holding a cube, and a parent and its child, each a cube too. The parent stands at
 * (1, 2, 3), turned a quarter about z and twice the size.
 **/
struct Placed {
    Placed() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        cube(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        parent(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())),
        child(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())) {
        cube->name("Cube");
        parent->name("Parent");
        child->name("Child");
        scene->add(cube);
        scene->add(parent);
        scene->add(child);
        BOOST_REQUIRE(scene->parent(child->id(), parent->id()));
        parent->translation(glm::vec3(1.0F, 2.0F, 3.0F));
        parent->rotation(v3d::editor::scene::fromEuler(glm::vec3(0.0F, 0.0F, 90.0F), Order::XYZ));
        parent->scale(glm::vec3(2.0F));
    }

    /**
     * @return where an item stands in the scene, as its world matrix taken apart
     **/
    v3d::type::Transform world(const v3d::editor::scene::item::Item& item) const {
        return v3d::editor::scene::evaluation::placement(scene->evaluate().placed(item.id()).world);
    }

    /**
     * Place items, @return the change made, which the case requires
     **/
    boost::shared_ptr<v3d::editor::command::Command> place(const v3d::editor::scene::Items& items, const Placing& placing) const {
        const std::expected<boost::shared_ptr<v3d::editor::command::Command>, v3d::type::Failure> placed =
            v3d::editor::command::place(scene, items, placing);
        BOOST_REQUIRE(placed.has_value());
        BOOST_REQUIRE(*placed);
        return *placed;
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> cube;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> parent;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> child;
};

/**
 * @return whether two vectors are within a ten thousandth of each other on every axis
 **/
bool near(const glm::vec3& first, const glm::vec3& second) {
    return std::abs(first.x - second.x) < 1e-4F && std::abs(first.y - second.y) < 1e-4F && std::abs(first.z - second.z) < 1e-4F;
}

/**
 * @return whether two rotations are the same turn, either sign of the quaternion
 **/
bool same(const glm::quat& first, const glm::quat& second) {
    return std::abs(glm::dot(first, second)) > 1.0F - 1e-5F;
}

BOOST_AUTO_TEST_SUITE(place_test)

/**
 * In the parent's space each value given is the item's own, and a value left out keeps its own.
 * Undo puts back the placement it had, and redo the one it was given.
 **/
BOOST_FIXTURE_TEST_CASE(each_value_is_set_in_the_parents_space, Placed) {
    cube->scale(glm::vec3(3.0F));
    const v3d::type::Transform before = cube->placement();
    const boost::shared_ptr<v3d::editor::command::Command> moved = place({ cube }, { .translation = glm::vec3(1.0F, -2.0F, 4.0F) });
    BOOST_CHECK_EQUAL(moved->name(), "place");
    BOOST_CHECK(cube->translation() == glm::vec3(1.0F, -2.0F, 4.0F));
    BOOST_CHECK(cube->scale() == glm::vec3(3.0F));

    const boost::shared_ptr<v3d::editor::command::Command> turned = place({ child }, { .rotation = glm::vec3(10.0F, 20.0F, 30.0F) });
    BOOST_CHECK(same(child->rotation(), v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), Order::XYZ)));
    BOOST_CHECK(child->translation() == glm::vec3(0.0F));

    const boost::shared_ptr<v3d::editor::command::Command> sized = place({ cube, child }, { .scale = glm::vec3(0.5F, 1.0F, 2.0F) });
    BOOST_CHECK(cube->scale() == glm::vec3(0.5F, 1.0F, 2.0F));
    BOOST_CHECK(child->scale() == glm::vec3(0.5F, 1.0F, 2.0F));
    BOOST_CHECK(cube->translation() == glm::vec3(1.0F, -2.0F, 4.0F));

    sized->undo();
    BOOST_CHECK(cube->scale() == glm::vec3(3.0F));
    BOOST_CHECK(child->scale() == glm::vec3(1.0F));
    turned->undo();
    moved->undo();
    BOOST_CHECK(cube->translation() == before.position);
    BOOST_CHECK(child->rotation() == glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    moved->redo();
    BOOST_CHECK(cube->translation() == glm::vec3(1.0F, -2.0F, 4.0F));
}

/**
 * A rotation's angles are turned in each item's own order, and the properties editor shows the
 * same angles, read from the current frame closest to zero.
 **/
BOOST_FIXTURE_TEST_CASE(a_rotation_turns_in_each_items_order, Placed) {
    const glm::vec3 angles(10.0F, 20.0F, 30.0F);
    for (const Order order : v3d::editor::scene::item::Item::ORDERS) {
        BOOST_TEST_CONTEXT(std::string(v3d::editor::scene::item::name(order))) {
            cube->order(order);
            const boost::shared_ptr<v3d::editor::command::Command> turned = place({ cube }, { .rotation = angles });
            BOOST_CHECK(same(cube->rotation(), v3d::editor::scene::fromEuler(angles, order)));
            const std::map<std::string, float> shown = v3d::editor::scene::values(cube->kind(), scene->evaluate().pose(*cube), glm::vec3(0.0F));
            BOOST_CHECK(near(glm::vec3(shown.at("rotation.x"), shown.at("rotation.y"), shown.at("rotation.z")), angles));
            turned->undo();
        }
    }
}

/**
 * In the scene's space the item ends where the values say, whatever its parent's placement. A
 * value left out keeps the item's own.
 **/
BOOST_FIXTURE_TEST_CASE(each_value_is_set_in_the_scenes_space, Placed) {
    child->translation(glm::vec3(0.5F, 0.0F, 0.0F));
    place({ child }, { .translation = glm::vec3(5.0F, -1.0F, 2.0F), .space = Placing::Space::Scene });
    BOOST_CHECK(near(world(*child).position, glm::vec3(5.0F, -1.0F, 2.0F)));
    BOOST_CHECK(child->rotation() == glm::quat(1.0F, 0.0F, 0.0F, 0.0F));

    const glm::vec3 angles(30.0F, -45.0F, 60.0F);
    child->order(Order::ZXY);
    place({ child }, { .rotation = angles, .scale = glm::vec3(1.0F, 3.0F, 4.0F), .space = Placing::Space::Scene });
    const v3d::type::Transform placed = world(*child);
    BOOST_CHECK(same(placed.rotation, v3d::editor::scene::fromEuler(angles, Order::ZXY)));
    BOOST_CHECK(near(placed.scale, glm::vec3(1.0F, 3.0F, 4.0F)));
    BOOST_CHECK(near(placed.position, glm::vec3(5.0F, -1.0F, 2.0F)));
    BOOST_CHECK(near(child->scale(), glm::vec3(0.5F, 1.5F, 2.0F)));
}

/**
 * An item and its parent placed together in the scene's space both end where the values say,
 * whichever is named first.
 **/
BOOST_FIXTURE_TEST_CASE(a_parent_is_placed_before_its_child, Placed) {
    place({ child, parent }, { .translation = glm::vec3(4.0F, 4.0F, 4.0F), .rotation = glm::vec3(0.0F, 90.0F, 0.0F), .space = Placing::Space::Scene });
    BOOST_CHECK(near(world(*parent).position, glm::vec3(4.0F)));
    BOOST_CHECK(near(world(*child).position, glm::vec3(4.0F)));
    BOOST_CHECK(same(world(*child).rotation, world(*parent).rotation));
    BOOST_CHECK(near(child->translation(), glm::vec3(0.0F)));
}

/**
 * Under a parent that scales unevenly, a rotation or a scale in the scene's space is refused, and
 * no item given is placed. A translation still is. Under a parent of no size on an axis nothing
 * can be placed in the scene's space.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_that_cannot_take_a_value_is_refused, Placed) {
    parent->scale(glm::vec3(1.0F, 2.0F, 1.0F));
    const auto refused = [this](const Placing& placing, const std::string& reason) {
        const v3d::type::Transform own = cube->placement();
        const v3d::type::Transform under = child->placement();
        const std::expected<boost::shared_ptr<v3d::editor::command::Command>, v3d::type::Failure> placed =
            v3d::editor::command::place(scene, { cube, child }, placing);
        BOOST_REQUIRE(!placed.has_value());
        BOOST_CHECK_EQUAL(placed.error().reason, reason);
        BOOST_CHECK(cube->placement().position == own.position);
        BOOST_CHECK(cube->placement().rotation == own.rotation);
        BOOST_CHECK(cube->placement().scale == own.scale);
        BOOST_CHECK(child->placement().position == under.position);
        BOOST_CHECK(child->placement().rotation == under.rotation);
        BOOST_CHECK(child->placement().scale == under.scale);
    };
    const std::string uneven = "place: Child's parents do not scale it evenly, so it cannot take a rotation or a scale in the scene's space";
    refused({ .rotation = glm::vec3(0.0F, 0.0F, 10.0F), .space = Placing::Space::Scene }, uneven);
    refused({ .scale = glm::vec3(2.0F), .space = Placing::Space::Scene }, uneven);

    place({ cube, child }, { .translation = glm::vec3(3.0F, 3.0F, 3.0F), .space = Placing::Space::Scene });
    BOOST_CHECK(near(world(*child).position, glm::vec3(3.0F)));
    BOOST_CHECK(near(cube->translation(), glm::vec3(3.0F)));
    place({ child }, { .rotation = glm::vec3(0.0F, 0.0F, 10.0F) });

    parent->scale(glm::vec3(1.0F, 0.0F, 1.0F));
    refused({ .translation = glm::vec3(1.0F), .space = Placing::Space::Scene },
        "place: Child's parents scale it by nothing on an axis, so it cannot be placed in the scene's space");
}

/**
 * With auto key on, the placement is keyed at the current frame on what was set and nothing
 * else, and undo takes back the key with it. With auto key off nothing is keyed. Values the item
 * holds already make no change.
 **/
BOOST_FIXTURE_TEST_CASE(auto_key_keys_what_was_set, Placed) {
    BOOST_CHECK(!v3d::editor::command::place(scene, { cube }, { .translation = glm::vec3(0.0F) }).value());
    place({ cube }, { .translation = glm::vec3(1.0F, 0.0F, 0.0F) });
    BOOST_CHECK(scene->curves(cube->id()).empty());

    scene->timeline({ .frame = 5, .autoKey = true });
    const boost::shared_ptr<v3d::editor::command::Command> keyed = place({ cube }, { .translation = glm::vec3(2.0F, 0.0F, 0.0F) });
    const v3d::editor::scene::Curves curves = scene->curves(cube->id());
    BOOST_CHECK_EQUAL(curves.size(), 1U);
    BOOST_REQUIRE(curves.contains("translation.x"));
    BOOST_CHECK_EQUAL(curves.at("translation.x").keys().size(), 1U);
    BOOST_CHECK_EQUAL(curves.at("translation.x").keys().front().frame, 5.0F);
    BOOST_CHECK_EQUAL(curves.at("translation.x").keys().front().value, 2.0F);

    const boost::shared_ptr<v3d::editor::command::Command> turned = place({ cube }, { .rotation = glm::vec3(0.0F, 0.0F, 45.0F) });
    for (const char* path : { "rotation.x", "rotation.y", "rotation.z" }) {
        BOOST_CHECK(scene->curves(cube->id()).contains(path));
    }
    BOOST_CHECK(!scene->curves(cube->id()).contains("scale.x"));
    turned->undo();
    keyed->undo();
    BOOST_CHECK(!scene->curves(cube->id()).contains("translation.x"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
