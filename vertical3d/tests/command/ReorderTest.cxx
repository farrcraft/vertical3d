/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::animation::Curve;
using v3d::editor::command::Reorder;
using Order = v3d::editor::scene::item::Item::Order;

/**
 * A scene holding one cube, turned by angles in XYZ.
 **/
struct Turned {
    Turned() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        cube(boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube())) {
        cube->rotation(v3d::editor::scene::fromEuler(ANGLES, Order::XYZ));
        scene->add(cube);
    }

    /**
     * @return the cube's rotation where a frame evaluates it
     **/
    glm::quat at(float frame) const {
        return scene->evaluate(frame).pose(*cube).placement.rotation;
    }

    static constexpr glm::vec3 ANGLES{ 30.0F, 40.0F, 50.0F };

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Mesh> cube;
};

/**
 * @return whether two rotations are the same turn, either sign of the quaternion
 **/
bool same(const glm::quat& first, const glm::quat& second) {
    return std::abs(glm::dot(first, second)) > 1.0F - 1e-5F;
}

/**
 * @return whether each of two sets of angles is within a thousandth of a degree of the other's
 **/
bool near(const glm::vec3& first, const glm::vec3& second) {
    return std::abs(first.x - second.x) < 1e-3F && std::abs(first.y - second.y) < 1e-3F && std::abs(first.z - second.z) < 1e-3F;
}

/**
 * A curve of keys with the interpolation given, on frames 1 and 10.
 **/
Curve keyed(float first, float last, Curve::Interpolation interpolation) {
    return Curve({ { .frame = 1.0F, .value = first, .interpolation = interpolation }, { .frame = 10.0F, .value = last, .interpolation = interpolation } });
}

BOOST_AUTO_TEST_SUITE(reorder_test)

/**
 * An item with no keys keeps its angles in the new order, so it turns, and undo and redo put
 * each end back. Keeping the pose instead leaves its rotation, and its angles are read anew.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_with_no_keys_keeps_its_angles_or_its_pose, Turned) {
    const glm::quat before = cube->rotation();
    Reorder angles(scene, { cube }, Order::ZXY, Reorder::Keep::Angles);
    BOOST_CHECK_EQUAL(angles.size(), 1U);
    BOOST_CHECK_EQUAL(angles.name(), "rotation order");
    angles.redo();
    BOOST_CHECK(cube->order() == Order::ZXY);
    BOOST_CHECK(near(v3d::editor::scene::eulerNear(cube->rotation(), glm::vec3(0.0F), Order::ZXY), ANGLES));
    BOOST_CHECK(!same(cube->rotation(), before));
    const glm::quat after = cube->rotation();
    angles.undo();
    BOOST_CHECK(cube->order() == Order::XYZ);
    BOOST_CHECK(cube->rotation() == before);
    angles.redo();
    BOOST_CHECK(cube->order() == Order::ZXY);
    BOOST_CHECK(cube->rotation() == after);
    angles.undo();

    Reorder pose(scene, { cube }, Order::ZXY, Reorder::Keep::Pose);
    pose.redo();
    BOOST_CHECK(cube->order() == Order::ZXY);
    BOOST_CHECK(cube->rotation() == before);
    BOOST_CHECK(scene->curves(cube->id()).empty());
    pose.undo();
    BOOST_CHECK(cube->order() == Order::XYZ);
    BOOST_CHECK(cube->rotation() == before);
}

/**
 * An item that already turns in the order, or is given twice, is one item or none.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_in_the_order_is_left_alone, Turned) {
    BOOST_CHECK(Reorder(scene, { cube }, Order::XYZ, Reorder::Keep::Angles).empty());
    BOOST_CHECK_EQUAL(Reorder(scene, { cube, cube }, Order::YXZ, Reorder::Keep::Angles).size(), 1U);
}

/**
 * Keeping the angles leaves an item's keys as they are, so each keyed frame turns through them
 * in the new order. The keyed rotation still shows at the current frame rather than becoming an
 * edit that is pending.
 **/
BOOST_FIXTURE_TEST_CASE(keeping_the_angles_keeps_the_keys, Turned) {
    BOOST_REQUIRE(scene->curve(cube->id(), "rotation.x", keyed(10.0F, 80.0F, Curve::Interpolation::Linear)));
    BOOST_REQUIRE(scene->curve(cube->id(), "rotation.y", keyed(20.0F, 60.0F, Curve::Interpolation::Linear)));
    BOOST_REQUIRE(scene->curve(cube->id(), "rotation.z", keyed(30.0F, 40.0F, Curve::Interpolation::Linear)));
    scene->frame(10);
    const v3d::editor::scene::Curves curves = scene->curves(cube->id());

    Reorder command(scene, { cube }, Order::YZX, Reorder::Keep::Angles);
    command.redo();
    BOOST_CHECK(scene->curves(cube->id()) == curves);
    BOOST_CHECK(same(at(1.0F), v3d::editor::scene::fromEuler(glm::vec3(10.0F, 20.0F, 30.0F), Order::YZX)));
    BOOST_CHECK(same(at(10.0F), v3d::editor::scene::fromEuler(glm::vec3(80.0F, 60.0F, 40.0F), Order::YZX)));
    BOOST_CHECK(same(scene->evaluate().pose(*cube).placement.rotation, at(10.0F)));
    command.undo();
    BOOST_CHECK(cube->order() == Order::XYZ);
    BOOST_CHECK(scene->curves(cube->id()) == curves);
    BOOST_CHECK(same(at(10.0F), v3d::editor::scene::fromEuler(glm::vec3(80.0F, 60.0F, 40.0F), Order::XYZ)));
    BOOST_CHECK(same(scene->evaluate().pose(*cube).placement.rotation, at(10.0F)));
    command.redo();
    BOOST_CHECK(cube->order() == Order::YZX);
    BOOST_CHECK(same(at(10.0F), v3d::editor::scene::fromEuler(glm::vec3(80.0F, 60.0F, 40.0F), Order::YZX)));
}

/**
 * Keeping the pose keys every frame any rotation curve has a key on, on all three angles, so each
 * of those frames turns the item as it did. An angle with no curve takes one, and a key keeps its
 * interpolation. Undo gives back the curves exactly, the missing one included, and redo the
 * new ones.
 **/
BOOST_FIXTURE_TEST_CASE(keeping_the_pose_keys_the_rotation_again, Turned) {
    BOOST_REQUIRE(scene->curve(cube->id(), "rotation.x", keyed(10.0F, 170.0F, Curve::Interpolation::Step)));
    Curve turned = keyed(20.0F, 60.0F, Curve::Interpolation::Linear);
    turned.set(5.0F, 85.0F);
    BOOST_REQUIRE(scene->curve(cube->id(), "rotation.y", turned));
    BOOST_REQUIRE(scene->curve(cube->id(), "translation.x", keyed(0.0F, 1.0F, Curve::Interpolation::Bezier)));
    const v3d::editor::scene::Curves curves = scene->curves(cube->id());
    const std::vector<float> frames{ 1.0F, 5.0F, 10.0F };
    std::vector<glm::quat> posed;
    posed.reserve(frames.size());
    for (const float frame : frames) {
        posed.push_back(at(frame));
    }

    Reorder command(scene, { cube }, Order::ZYX, Reorder::Keep::Pose);
    command.redo();
    BOOST_CHECK(cube->order() == Order::ZYX);
    const v3d::editor::scene::Curves rekeyed = scene->curves(cube->id());
    for (std::size_t index = 0; index < frames.size(); index++) {
        BOOST_CHECK(same(at(frames[index]), posed[index]));
    }
    for (const char* path : { "rotation.x", "rotation.y", "rotation.z" }) {
        BOOST_REQUIRE(rekeyed.contains(path));
        BOOST_CHECK_EQUAL(rekeyed.at(path).keys().size(), frames.size());
    }
    BOOST_CHECK(rekeyed.at("rotation.x").keys().front().interpolation == Curve::Interpolation::Step);
    BOOST_CHECK(rekeyed.at("translation.x") == curves.at("translation.x"));
    BOOST_CHECK(rekeyed.at("rotation.x") != curves.at("rotation.x"));

    command.undo();
    BOOST_CHECK(cube->order() == Order::XYZ);
    BOOST_CHECK(scene->curves(cube->id()) == curves);
    command.redo();
    BOOST_CHECK(scene->curves(cube->id()) == rekeyed);
    BOOST_CHECK(cube->order() == Order::ZYX);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
