/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Group.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::animation::Curve;
using v3d::editor::command::Rest;
using v3d::editor::scene::item::Item;
using v3d::editor::scene::item::Joint;
using v3d::type::Transform;

/**
 * An arm, which is a joint beneath a turned and moved group, and a hand beneath the arm. Both rest
 * away from their parents' origins, and the arm is posed.
 **/
struct Armed {
    Armed() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        body(boost::make_shared<v3d::editor::scene::item::Group>()),
        arm(boost::make_shared<Joint>()),
        hand(boost::make_shared<Joint>()) {
        body->name("Body");
        arm->name("Arm");
        hand->name("Hand");
        body->placement({ .position = glm::vec3(3.0F, 0.0F, -1.0F), .rotation = turn(glm::vec3(0.0F, 0.0F, 90.0F)) });
        arm->rest({ .position = glm::vec3(1.0F, 2.0F, 0.0F), .rotation = turn(glm::vec3(0.0F, 90.0F, 0.0F)), .scale = glm::vec3(1.0F, 2.0F, 1.0F) });
        hand->rest({ .position = glm::vec3(1.0F, 0.0F, 0.0F) });
        scene->add(body);
        scene->add(arm);
        scene->add(hand);
        BOOST_REQUIRE(scene->parent(arm->id(), body->id()));
        BOOST_REQUIRE(scene->parent(hand->id(), arm->id()));
        arm->placement(bent);
    }

    void key(const std::string& path, const std::vector<Curve::Key>& keys) const {
        BOOST_REQUIRE(scene->curve(arm->id(), path, Curve(keys)));
    }

    /**
     * Keys on every part of the arm: two angles, a translation on x and a scale on z.
     **/
    void keyed() const {
        key("rotation.x", { { .frame = 0.0F, .value = 0.0F }, { .frame = 10.0F, .value = 80.0F } });
        key("rotation.z", { { .frame = 0.0F, .value = 20.0F }, { .frame = 20.0F, .value = -50.0F } });
        key("translation.x", { { .frame = 0.0F, .value = 1.0F, .in = 0.0F, .out = 0.5F, .automatic = false }, { .frame = 20.0F, .value = 4.0F } });
        key("scale.z", { { .frame = 5.0F, .value = 1.0F }, { .frame = 20.0F, .value = 3.0F, .in = 0.25F, .out = 0.0F, .automatic = false } });
        scene->frame(10);
    }

    glm::mat4 world(const Item& item) const {
        return scene->evaluate().placed(item.id()).world;
    }

    glm::mat4 world(const Item& item, float frame) const {
        return scene->evaluate(frame).placed(item.id()).world;
    }

    boost::shared_ptr<Rest> take(const v3d::editor::scene::Items& items, Rest::Keep keep = Rest::Keep::Keys) const {
        const Rest::Made made = Rest::take(scene, items, keep);
        BOOST_REQUIRE(made.has_value());
        return *made;
    }

    static glm::quat turn(const glm::vec3& degrees) {
        return v3d::editor::scene::fromEuler(degrees, Item::Order::XYZ);
    }

    const Transform bent{ .position = glm::vec3(0.0F, 1.0F, 0.5F), .rotation = turn(glm::vec3(10.0F, 0.0F, 30.0F)), .scale = glm::vec3(1.0F, 1.0F, 2.0F) };

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Group> body;
    boost::shared_ptr<Joint> arm;
    boost::shared_ptr<Joint> hand;
};

bool near(const glm::mat4& first, const glm::mat4& second) {
    for (int column = 0; column < 4; column++) {
        if (glm::distance(first[column], second[column]) > 1e-4F) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(rest_test)

/**
 * A joint with no keys stays where it is as its pose becomes its rest, and so does what is beneath
 * it. Its own values are then those of a joint at rest.
 **/
BOOST_FIXTURE_TEST_CASE(a_pose_becomes_the_rest, Armed) {
    const glm::mat4 armWas = world(*arm);
    const glm::mat4 handWas = world(*hand);
    const Transform restWas = arm->rest();
    // the arm is given twice, and the hand stands at its rest
    const boost::shared_ptr<Rest> command = take({ arm, hand, arm });
    BOOST_CHECK_EQUAL(command->name(), "rest");
    BOOST_CHECK_EQUAL(command->size(), 1U);
    BOOST_CHECK(arm->rest().position == restWas.position);

    command->redo();
    BOOST_CHECK(near(world(*arm), armWas));
    BOOST_CHECK(near(world(*hand), handWas));
    BOOST_CHECK(arm->matrix() == glm::mat4(1.0F));
    BOOST_CHECK(near(arm->rest().matrix(), v3d::editor::scene::item::posed(restWas, bent).matrix()));
    BOOST_CHECK(take({ arm, hand })->empty());

    command->undo();
    BOOST_CHECK(arm->rest().matrix() == restWas.matrix());
    BOOST_CHECK(arm->matrix() == bent.matrix());
}

/**
 * Keeping the keys leaves every curve as it was, and the motion is then measured from the new rest.
 * No edit is left pending, so the current frame shows the curves.
 **/
BOOST_FIXTURE_TEST_CASE(keys_kept_follow_the_new_rest, Armed) {
    keyed();
    const v3d::editor::scene::Curves curves = scene->curves(arm->id());
    const Transform shown = scene->evaluate().pose(*arm).placement;
    const Transform stood = scene->evaluate().pose(*arm).stands();
    const glm::mat4 was = world(*arm);
    const boost::shared_ptr<Rest> command = take({ arm });
    command->redo();
    BOOST_CHECK(scene->curves(arm->id()) == curves);
    BOOST_CHECK(near(world(*arm), world(*arm, 10.0F)));
    // y of the translation has no curve, so the rest took it, and x is keyed from there
    BOOST_CHECK_CLOSE(scene->evaluate().pose(*arm).stands().position.x, stood.position.x + shown.position.x, 0.001);
    BOOST_CHECK_CLOSE(scene->evaluate().pose(*arm).stands().position.y, stood.position.y, 0.001);

    command->undo();
    BOOST_CHECK(near(world(*arm), was));
    BOOST_CHECK(near(world(*arm, 10.0F), was));
}

/**
 * Keeping the motion measures the keys again, so the joint stands where it stood at every key. A
 * translation and a scale keep their curves' shape between keys as well.
 **/
BOOST_FIXTURE_TEST_CASE(motion_kept_stands_where_it_did, Armed) {
    keyed();
    std::vector<glm::mat4> before;
    const std::vector<float> frames{ 0.0F, 10.0F, 20.0F };
    before.reserve(frames.size());
    for (const float frame : frames) {
        before.push_back(world(*arm, frame));
    }
    const auto between = [this](float frame) {
        const Transform stands = scene->evaluate(frame).pose(*arm).stands();
        return glm::vec4(stands.position, stands.scale.z);
    };
    const glm::vec4 was = between(13.0F);
    const v3d::editor::scene::Curves curves = scene->curves(arm->id());

    const boost::shared_ptr<Rest> command = take({ arm }, Rest::Keep::Motion);
    command->redo();
    for (std::size_t each = 0; each < frames.size(); each++) {
        BOOST_CHECK(near(world(*arm, frames[each]), before[each]));
    }
    BOOST_CHECK(near(world(*arm), before[1]));
    BOOST_CHECK_SMALL(glm::distance(between(13.0F), was), 1e-4F);
    // the rest is the pose of frame 10, where the rotation is then nothing
    for (const char* path : { "rotation.x", "rotation.y", "rotation.z" }) {
        BOOST_CHECK_SMALL(scene->curves(arm->id()).at(path).sample(10.0F), 0.01F);
    }

    command->undo();
    BOOST_CHECK(scene->curves(arm->id()) == curves);
    BOOST_CHECK(near(world(*arm), before[1]));
}

/**
 * An edit pending on a keyed value goes into the rest, and undo puts it back pending.
 **/
BOOST_FIXTURE_TEST_CASE(a_pending_edit_goes_into_the_rest, Armed) {
    keyed();
    const float curve = scene->evaluate().pose(*arm).placement.position.x;
    arm->translation(glm::vec3(9.0F, 1.0F, 0.5F));
    BOOST_CHECK_CLOSE(scene->evaluate().pose(*arm).placement.position.x, 9.0F, 0.001);
    const boost::shared_ptr<Rest> command = take({ arm });
    command->redo();
    BOOST_CHECK_CLOSE(arm->rest().position.x, 10.0F, 0.001);
    BOOST_CHECK_CLOSE(scene->evaluate().pose(*arm).placement.position.x, curve, 0.001);
    command->undo();
    BOOST_CHECK_CLOSE(scene->evaluate().pose(*arm).placement.position.x, 9.0F, 0.001);
    scene->frame(10);
    BOOST_CHECK_CLOSE(scene->evaluate().pose(*arm).placement.position.x, curve, 0.001);
}

BOOST_FIXTURE_TEST_CASE(a_rest_is_refused, Armed) {
    const Rest::Made grouped = Rest::take(scene, { arm, body }, Rest::Keep::Keys);
    BOOST_REQUIRE(!grouped.has_value());
    BOOST_CHECK_EQUAL(grouped.error().reason, "rest: Body is not a joint, and only a joint has a rest");
    arm->scale(glm::vec3(1.0F, 0.0F, 1.0F));
    const Rest::Made flat = Rest::take(scene, { arm }, Rest::Keep::Keys);
    BOOST_REQUIRE(!flat.has_value());
    BOOST_CHECK_EQUAL(flat.error().reason, "rest: Arm is scaled to zero, which no rest can be");
}

/**
 * A joint given another parent stays where it was, and takes another rest. Its pose and its
 * keys are measured from the new rest as they are.
 **/
BOOST_FIXTURE_TEST_CASE(a_parent_changes_a_joints_rest, Armed) {
    const glm::mat4 was = world(*arm);
    const glm::mat4 handWas = world(*hand);
    const Transform restWas = arm->rest();
    v3d::editor::command::Parent command(scene, { .item = arm, .parent = nullptr });
    command.redo();
    BOOST_CHECK(near(world(*arm), was));
    BOOST_CHECK(near(world(*hand), handWas));
    BOOST_CHECK(arm->matrix() == bent.matrix());
    BOOST_CHECK(!near(arm->rest().matrix(), restWas.matrix()));
    command.undo();
    BOOST_CHECK(near(world(*arm), was));
    BOOST_CHECK(arm->rest().matrix() == restWas.matrix());
}

/**
 * A group takes a joint's rest along, with its parent and without it.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_changes_a_joints_rest, Armed) {
    const glm::mat4 was = world(*arm);
    const Transform restWas = arm->rest();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> beside = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene->add(beside);
    for (const v3d::editor::scene::Items& gathered : { v3d::editor::scene::Items{ arm }, v3d::editor::scene::Items{ arm, beside } }) {
        v3d::editor::command::Group command(scene, gathered);
        command.redo();
        BOOST_CHECK(scene->parent(arm->id()) == command.group());
        BOOST_CHECK(near(world(*arm), was));
        BOOST_CHECK(arm->matrix() == bent.matrix());
        command.undo();
        BOOST_CHECK(near(world(*arm), was));
        BOOST_CHECK(arm->rest().matrix() == restWas.matrix());
    }
}

/**
 * A joint placed by value stands where the values say in its parent's space or the scene's, and its
 * rest is left alone. A part no value is given for keeps the joint's own numbers.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_is_placed_where_the_values_say, Armed) {
    const Transform restWas = arm->rest();
    const v3d::editor::scene::Items given{ arm };
    const auto placed = v3d::editor::command::place(scene, given, { .translation = glm::vec3(5.0F, 6.0F, 7.0F) });
    BOOST_REQUIRE(placed.has_value());
    BOOST_CHECK(scene->evaluate().pose(*arm).stands().position == glm::vec3(5.0F, 6.0F, 7.0F));
    BOOST_CHECK(arm->translation() == glm::vec3(4.0F, 4.0F, 7.0F));
    BOOST_CHECK(arm->rotation() == bent.rotation);
    BOOST_CHECK(arm->scale() == bent.scale);
    BOOST_CHECK(arm->rest().matrix() == restWas.matrix());

    // in the parent's space the angles are those it stands at, not those from its rest
    BOOST_REQUIRE(v3d::editor::command::place(scene, given, { .rotation = glm::vec3(0.0F, 90.0F, 0.0F), .scale = glm::vec3(2.0F) }).has_value());
    BOOST_CHECK_SMALL(1.0F - std::abs(arm->rotation().w), 1e-5F);
    BOOST_CHECK_SMALL(glm::distance(arm->scale(), glm::vec3(2.0F, 1.0F, 2.0F)), 1e-5F);

    // in the scene's space both are placed, the hand beneath where the arm was put
    BOOST_REQUIRE(v3d::editor::command::place(scene, { hand, arm }, { .translation = glm::vec3(1.0F, 1.0F, 1.0F),
        .space = v3d::editor::command::Placing::Space::Scene }).has_value());
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(world(*arm)[3]), glm::vec3(1.0F)), 1e-4F);
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(world(*hand)[3]), glm::vec3(1.0F)), 1e-4F);
    BOOST_CHECK(hand->rest().position == glm::vec3(1.0F, 0.0F, 0.0F));

    // auto key keys only what was set, in the joint's own numbers
    v3d::editor::scene::Timeline timeline = scene->timeline();
    timeline.autoKey = true;
    scene->timeline(timeline);
    BOOST_REQUIRE(v3d::editor::command::place(scene, given, { .translation = glm::vec3(2.0F, 2.0F, 3.0F) }).has_value());
    const v3d::editor::scene::Curves curves = scene->curves(arm->id());
    BOOST_CHECK_EQUAL(curves.size(), 3U);
    BOOST_CHECK_EQUAL(curves.at("translation.x").sample(0.0F), 1.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
