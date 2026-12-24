/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Create.h>
#include <vertical3d/src/command/Group.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/command/Reorder.h>
#include <vertical3d/src/command/Rest.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::animation::Curve;
using v3d::editor::command::Placing;
using v3d::editor::command::Rest;
using v3d::editor::scene::item::Item;

/**
 * A figure turned in the world by the group it is beneath: a stretched torso, and an arm and a leg
 * beneath the torso. The arm is posed.
 **/
struct Figure {
    Figure() :
        scene(boost::make_shared<v3d::editor::scene::Scene>()),
        body(boost::make_shared<v3d::editor::scene::item::Group>()),
        torso(add("Torso", { .rest = { .translation = glm::vec2(1.0F, 0.0F), .rotation = 25.0F, .scale = glm::vec2(2.0F, 1.0F) } })),
        arm(add("Arm", { .own = { .translation = glm::vec2(0.0F, 0.5F), .rotation = 40.0F, .scale = glm::vec2(1.0F, 1.25F), .shear = glm::vec2(4.0F, 0.0F) },
            .rest = { .translation = glm::vec2(2.0F, 0.0F), .rotation = 30.0F } })),
        leg(add("Leg", { .rest = { .translation = glm::vec2(0.0F, -1.0F), .rotation = -90.0F } })) {
        body->name("Body");
        body->placement({ .position = glm::vec3(3.0F, 1.0F, -2.0F), .rotation = v3d::editor::scene::fromEuler(glm::vec3(0.0F, 90.0F, 0.0F), Item::Order::XYZ),
            .scale = glm::vec3(2.0F) });
        scene->add(body);
        BOOST_REQUIRE(scene->parent(torso->id(), body->id()));
        BOOST_REQUIRE(scene->parent(arm->id(), torso->id()));
        BOOST_REQUIRE(scene->parent(leg->id(), torso->id()));
    }

    boost::shared_ptr<flat::Joint> add(const std::string& name, const flat::Pose& pose) const {
        const boost::shared_ptr<flat::Joint> joint = boost::make_shared<flat::Joint>();
        joint->name(name);
        joint->pose(pose);
        scene->add(joint);
        return joint;
    }

    glm::mat4 world(const Item& item) const {
        return scene->evaluate().placed(item.id()).world;
    }

    glm::mat4 world(const Item& item, float frame) const {
        return scene->evaluate(frame).placed(item.id()).world;
    }

    std::expected<boost::shared_ptr<v3d::editor::command::Command>, v3d::type::Failure> place(const Placing& placing) const {
        return v3d::editor::command::place(scene, { arm }, placing);
    }

    boost::shared_ptr<v3d::editor::scene::Scene> scene;
    boost::shared_ptr<v3d::editor::scene::item::Group> body;
    boost::shared_ptr<flat::Joint> torso;
    boost::shared_ptr<flat::Joint> arm;
    boost::shared_ptr<flat::Joint> leg;
};

bool near(const glm::mat4& first, const glm::mat4& second) {
    for (int column = 0; column < 4; column++) {
        if (glm::distance(first[column], second[column]) > 1e-3F) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(flat_joint_command_test)

/**
 * A joint given another parent, or none, stays where it was, whatever it inherits, by a change of
 * its rest alone. An undo puts it back exactly.
 **/
BOOST_AUTO_TEST_CASE(a_joint_given_another_parent_stays_where_it_was) {
    for (const flat::Inherit inherit : flat::INHERITS) {
        const Figure figure;
        flat::Pose pose = figure.arm->pose();
        pose.inherit = inherit;
        figure.arm->pose(pose);
        const glm::mat4 was = figure.world(*figure.arm);
        for (const boost::shared_ptr<Item>& parent : std::vector<boost::shared_ptr<Item>>{ figure.leg, figure.body }) {
            BOOST_TEST_CONTEXT(flat::name(inherit) << " " << parent->name()) {
                v3d::editor::command::Parent command(figure.scene, { .item = figure.arm, .parent = parent });
                BOOST_REQUIRE(!command.empty());
                command.redo();
                BOOST_CHECK(near(figure.world(*figure.arm), was));
                BOOST_CHECK(figure.arm->pose().own == pose.own);
                BOOST_CHECK(figure.arm->pose().inherit == inherit);
                command.undo();
                BOOST_CHECK(figure.arm->pose() == pose);
                BOOST_CHECK(figure.scene->parent(figure.arm->id()) == figure.torso);
            }
        }
    }
}

/**
 * A joint taken to another plane keeps what lies in that plane. Beneath a parent scaled to nothing
 * it keeps its rest.
 **/
BOOST_AUTO_TEST_CASE(a_joint_goes_to_the_plane_it_is_moved_to) {
    const Figure figure;
    v3d::editor::command::Parent out(figure.scene, { .item = figure.torso, .parent = {} });
    out.redo();
    const glm::mat4 world = figure.world(*figure.torso);
    BOOST_CHECK_SMALL(world[3].z, 1e-4F);
    BOOST_CHECK_CLOSE(world[3].x, 3.0F, 1e-2F);
    out.undo();

    flat::Pose thin = figure.leg->pose();
    thin.own.scale.x = 0.0F;
    figure.leg->pose(thin);
    const flat::Pose was = figure.arm->pose();
    v3d::editor::command::Parent under(figure.scene, { .item = figure.arm, .parent = figure.leg });
    under.redo();
    BOOST_CHECK(figure.arm->pose() == was);
}

/**
 * Joints grouped stay where they were, in a figure of their own whose plane is the group's.
 **/
BOOST_AUTO_TEST_CASE(grouped_joints_stay_where_they_were) {
    const Figure figure;
    const glm::mat4 arm = figure.world(*figure.arm);
    const glm::mat4 leg = figure.world(*figure.leg);
    const flat::Pose was = figure.arm->pose();
    v3d::editor::command::Group command(figure.scene, { figure.arm, figure.leg });
    command.redo();
    BOOST_CHECK(figure.scene->parent(command.group()->id()) == figure.torso);
    BOOST_CHECK(near(figure.world(*figure.arm), arm));
    BOOST_CHECK(near(figure.world(*figure.leg), leg));
    BOOST_CHECK(figure.arm->pose().own == was.own);
    command.undo();
    BOOST_CHECK(figure.arm->pose() == was);
    BOOST_CHECK(near(figure.world(*figure.leg), leg));
}

/**
 * A joint's name in its rig is its own in the figure it goes into, and an undo gives back the old
 * one. Two figures can each have a joint of one name.
 **/
BOOST_AUTO_TEST_CASE(a_name_in_a_rig_is_unique_in_its_figure) {
    const Figure figure;
    const boost::shared_ptr<v3d::editor::scene::item::Group> other = boost::make_shared<v3d::editor::scene::item::Group>();
    figure.scene->add(other);
    const boost::shared_ptr<flat::Joint> twin = figure.add("Arm", {});
    const boost::shared_ptr<flat::Joint> hand = figure.add("Hand", {});
    BOOST_REQUIRE(figure.scene->parent(twin->id(), other->id()));
    BOOST_REQUIRE(figure.scene->parent(hand->id(), twin->id()));
    BOOST_CHECK_EQUAL(twin->name(), "Arm.001");
    twin->givenName("Arm");
    hand->givenName("Leg");

    v3d::editor::command::Parent command(figure.scene, { .item = twin, .parent = figure.torso });
    command.redo();
    BOOST_CHECK_EQUAL(twin->rigName(), "Arm.001");
    BOOST_CHECK_EQUAL(hand->rigName(), "Leg.001");
    BOOST_CHECK_EQUAL(figure.arm->rigName(), "Arm");
    // an item's name is kept from those its figure's joints have in the rig, when it is the
    // joint's too
    twin->givenName("Wrist");
    BOOST_CHECK_EQUAL(figure.scene->available("Wrist", *figure.arm), "Wrist.001");
    BOOST_CHECK_EQUAL(figure.scene->available("Wrist", *figure.body), "Wrist");
    command.undo();
    BOOST_CHECK_EQUAL(twin->rigName(), "Arm");
    BOOST_CHECK_EQUAL(hand->rigName(), "Leg");

    // a new joint beneath one of the figure is given a name there as well
    const boost::shared_ptr<flat::Joint> made = boost::make_shared<flat::Joint>();
    made->name("Finger");
    hand->givenName("Finger");
    v3d::editor::command::Create create(figure.scene, made, "2D joint", hand);
    create.redo();
    BOOST_CHECK_EQUAL(made->name(), "Finger");
    BOOST_CHECK_EQUAL(made->rigName(), "Finger.001");

    // the joints of two figures meet in a group
    v3d::editor::command::Group group(figure.scene, { figure.arm, twin });
    group.redo();
    BOOST_CHECK_EQUAL(figure.arm->rigName(), "Arm");
    BOOST_CHECK_EQUAL(twin->rigName(), "Arm.001");
    group.undo();
    BOOST_CHECK_EQUAL(twin->rigName(), "Arm");
}

/**
 * A pose becomes the rest and the joint stays where it is. With its motion kept, a keyed joint
 * moves as it did at every frame, between its keys too.
 **/
BOOST_AUTO_TEST_CASE(a_pose_becomes_the_rest) {
    const Figure figure;
    const auto key = [&figure](const std::string& path, float first, float last) {
        BOOST_REQUIRE(figure.scene->curve(figure.arm->id(), path, Curve({ { .frame = 0.0F, .value = first }, { .frame = 20.0F, .value = last } })));
    };
    key("rotation", 0.0F, 500.0F);
    key("translation.y", 0.0F, 3.0F);
    key("scale.x", 1.0F, 4.0F);
    key("shear.y", 0.0F, 30.0F);
    figure.scene->frame(10);
    const std::vector<float> frames{ 0.0F, 3.0F, 10.0F, 17.5F, 20.0F };
    std::vector<glm::mat4> was;
    was.reserve(frames.size());
    for (const float frame : frames) {
        was.push_back(figure.world(*figure.arm, frame));
    }
    const flat::Pose before = figure.arm->pose();
    const Rest::Made made = Rest::take(figure.scene, { figure.arm, figure.leg }, Rest::Keep::Motion);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK_EQUAL((*made)->size(), 1U);
    (*made)->redo();
    BOOST_CHECK(figure.arm->pose().own == flat::Placement());
    BOOST_CHECK_GT(figure.arm->pose().rest.rotation, 200.0F);
    for (std::size_t index = 0; index < frames.size(); index++) {
        BOOST_CHECK(near(figure.world(*figure.arm, frames[index]), was[index]));
    }
    (*made)->undo();
    BOOST_CHECK(figure.arm->pose() == before);
    for (std::size_t index = 0; index < frames.size(); index++) {
        BOOST_CHECK(near(figure.world(*figure.arm, frames[index]), was[index]));
    }

    flat::Pose thin = figure.leg->pose();
    thin.own.scale.y = 0.0F;
    figure.leg->pose(thin);
    BOOST_CHECK(!Rest::take(figure.scene, { figure.leg }, Rest::Keep::Keys).has_value());
}

/**
 * Values in the parent's space are where the joint stands there, and its rest is left as it is. A
 * part no value is given for keeps the joint's own numbers.
 **/
BOOST_AUTO_TEST_CASE(a_joint_is_placed_in_its_parents_plane) {
    const Figure figure;
    const flat::Pose was = figure.arm->pose();
    const auto placed = figure.place({ .translation = glm::vec3(5.0F, 6.0F, 0.0F), .rotation = glm::vec3(0.0F, 0.0F, 720.0F) });
    BOOST_REQUIRE(placed.has_value());
    BOOST_REQUIRE(*placed);
    const flat::Placement stands = figure.arm->pose().stands();
    BOOST_CHECK(stands.translation == glm::vec2(5.0F, 6.0F));
    BOOST_CHECK_EQUAL(stands.rotation, 720.0F);
    BOOST_CHECK(figure.arm->pose().rest == was.rest);
    BOOST_CHECK(figure.arm->pose().own.scale == was.own.scale);
    BOOST_CHECK(figure.arm->pose().own.shear == was.own.shear);
    (*placed)->undo();
    BOOST_CHECK(figure.arm->pose() == was);

    BOOST_CHECK(!figure.place({ .translation = glm::vec3(0.0F, 0.0F, 1.0F) }).has_value());
    BOOST_CHECK(!figure.place({ .rotation = glm::vec3(10.0F, 0.0F, 0.0F) }).has_value());
    BOOST_CHECK(figure.arm->pose() == was);
}

/**
 * Values in the scene's space put a joint there beneath a parent that does not scale evenly,
 * whatever it inherits, as long as they are in the figure's plane. The plane here is the one at x
 * = 3.
 **/
BOOST_AUTO_TEST_CASE(a_joint_is_placed_in_the_scene) {
    for (const flat::Inherit inherit : flat::INHERITS) {
        const Figure figure;
        flat::Pose pose = figure.arm->pose();
        pose.inherit = inherit;
        pose.own.shear = glm::vec2(0.0F);
        figure.arm->pose(pose);
        BOOST_TEST_CONTEXT(flat::name(inherit)) {
            const glm::vec3 to(3.0F, 4.0F, -7.0F);
            const auto moved = figure.place({ .translation = to, .space = Placing::Space::Scene });
            BOOST_REQUIRE(moved.has_value());
            BOOST_CHECK_SMALL(glm::distance(glm::vec3(figure.world(*figure.arm)[3]), to), 1e-3F);
            BOOST_CHECK_EQUAL(figure.arm->pose().own.rotation, pose.own.rotation);
            // turned as the figure is, so its axes are those of the group's plane
            const auto turned = figure.place({ .rotation = glm::vec3(0.0F, 90.0F, 0.0F), .space = Placing::Space::Scene });
            BOOST_REQUIRE(turned.has_value());
            const glm::vec3 along(figure.world(*figure.arm)[0]);
            BOOST_CHECK_SMALL(glm::distance(glm::normalize(along), glm::vec3(0.0F, 0.0F, -1.0F)), 1e-3F);
            BOOST_CHECK_SMALL(glm::distance(glm::vec3(figure.world(*figure.arm)[3]), to), 1e-3F);
            const auto grown = figure.place({ .scale = glm::vec3(3.0F, 5.0F, 9.0F), .space = Placing::Space::Scene });
            BOOST_REQUIRE(grown.has_value());
            BOOST_CHECK_CLOSE(glm::length(glm::vec3(figure.world(*figure.arm)[0])), 3.0F, 1e-1F);
            BOOST_CHECK_CLOSE(glm::length(glm::vec3(figure.world(*figure.arm)[1])), 5.0F, 1e-1F);
        }
        const flat::Pose was = figure.arm->pose();
        BOOST_CHECK(!figure.place({ .translation = glm::vec3(4.0F, 0.0F, 0.0F), .space = Placing::Space::Scene }).has_value());
        BOOST_CHECK(!figure.place({ .rotation = glm::vec3(0.0F), .space = Placing::Space::Scene }).has_value());
        figure.body->scale(glm::vec3(1.0F, 2.0F, 1.0F));
        BOOST_CHECK(!figure.place({ .scale = glm::vec3(1.0F), .space = Placing::Space::Scene }).has_value());
        BOOST_CHECK(figure.arm->pose() == was);
    }
}

/**
 * A joint placed with auto key on is keyed on the numbers that changed.
 **/
BOOST_AUTO_TEST_CASE(a_placed_joint_is_keyed) {
    const Figure figure;
    v3d::editor::scene::Timeline timeline = figure.scene->timeline();
    timeline.autoKey = true;
    figure.scene->timeline(timeline);
    const auto placed = figure.place({ .rotation = glm::vec3(0.0F, 0.0F, 400.0F) });
    BOOST_REQUIRE(placed.has_value());
    const v3d::editor::scene::Curves curves = figure.scene->curves(figure.arm->id());
    BOOST_REQUIRE_EQUAL(curves.size(), 1U);
    BOOST_CHECK_CLOSE(curves.at("rotation").keys().front().value, 370.0F, 1e-3F);
    (*placed)->undo();
    BOOST_CHECK(figure.scene->curves(figure.arm->id()).empty());
}

/**
 * A joint has one angle, so it takes no rotation order.
 **/
BOOST_AUTO_TEST_CASE(a_joint_takes_no_rotation_order) {
    const Figure figure;
    using v3d::editor::command::Reorder;
    BOOST_CHECK(Reorder(figure.scene, { figure.arm }, Item::Order::ZYX, Reorder::Keep::Pose).empty());
    BOOST_CHECK(!figure.scene->order(figure.arm->id(), Item::Order::ZYX, glm::quat(1.0F, 0.0F, 0.0F, 0.0F)));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
