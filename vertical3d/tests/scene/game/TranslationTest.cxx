/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/model/Model.h>
#include <vertical3d/src/scene/exchange/Skinned.h>
#include <vertical3d/src/scene/game/Source.h>
#include <vertical3d/src/scene/game/Translation.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::editor::scene;
using scene::exchange::Skinned;
using scene::game::Source;
using scene::game::Translation;
using scene::item::Group;
using scene::item::Joint;
using scene::item::Mesh;

constexpr float CLOSE = 1e-5F;

glm::quat aboutZ(float degrees);

/**
 * A leg beneath a group that is moved and doubled. Between the hip and the knee is a group that is
 * moved along z. The knee rests a quarter turn about z from it. The knee is added before the hip,
 * and beside the leg is a joint of another skeleton.
 **/
struct Leg {
    Leg() {
        const auto add = [this](const boost::shared_ptr<scene::item::Item>& item, const std::string& name) {
            item->name(name);
            held.add(item);
        };
        add(knee, "Knee");
        add(other, "Other");
        add(toe, "Toe");
        add(rig, "Rig");
        add(hip, "Hip");
        add(spacer, "Spacer");
        BOOST_REQUIRE(held.parent(hip->id(), rig->id()));
        BOOST_REQUIRE(held.parent(spacer->id(), hip->id()));
        BOOST_REQUIRE(held.parent(knee->id(), spacer->id()));
        BOOST_REQUIRE(held.parent(toe->id(), knee->id()));
        rig->translation(glm::vec3(1.0F, 0.0F, 0.0F));
        rig->scale(glm::vec3(2.0F));
        hip->rest({ .position = glm::vec3(0.0F, 1.0F, 0.0F) });
        spacer->translation(glm::vec3(0.0F, 0.0F, 3.0F));
        knee->rest({ .position = glm::vec3(0.0F, -2.0F, 0.0F), .rotation = aboutZ(90.0F) });
        toe->rest({ .position = glm::vec3(1.0F, 0.0F, 0.0F), .scale = glm::vec3(1.0F, 0.5F, 1.0F) });
    }

    boost::shared_ptr<Group> rig = boost::make_shared<Group>();
    boost::shared_ptr<Group> spacer = boost::make_shared<Group>();
    boost::shared_ptr<Joint> hip = boost::make_shared<Joint>();
    boost::shared_ptr<Joint> knee = boost::make_shared<Joint>();
    boost::shared_ptr<Joint> toe = boost::make_shared<Joint>();
    boost::shared_ptr<Joint> other = boost::make_shared<Joint>();
    scene::Scene held;
};

glm::quat aboutZ(float degrees) {
    return glm::angleAxis(glm::radians(degrees), glm::vec3(0.0F, 0.0F, 1.0F));
}

/** Check a joint's three parts. A turn and its negative are one turn. **/
template <typename T>
void checkJoint(const T& joint, const glm::vec3& translation, const glm::quat& rotation, const glm::vec3& scale) {
    BOOST_CHECK_SMALL(glm::distance(joint.translation, translation), CLOSE);
    BOOST_CHECK_CLOSE(std::abs(glm::dot(joint.rotation, rotation)), 1.0F, 1e-3F);
    BOOST_CHECK_SMALL(glm::distance(joint.scale, scale), CLOSE);
}

/** The world matrices of a pose, found with every inverse bind taken out. **/
std::vector<glm::mat4> worlds(v3d::animation::Skeleton skeleton, const v3d::animation::Pose& pose) {
    for (v3d::animation::Skeleton::Joint& joint : skeleton.joints) {
        joint.inverseBind = glm::mat4(1.0F);
    }
    std::vector<glm::mat4> made;
    v3d::animation::palette(skeleton, pose, &made);
    return made;
}

bool same(const glm::mat4& one, const glm::mat4& two) {
    for (int column = 0; column < 4; column++) {
        if (!(glm::distance(one[column], two[column]) <= 1e-4F)) {
            return false;
        }
    }
    return true;
}

BOOST_AUTO_TEST_SUITE(game_translation_test)

/**
 * The skeleton of any one of its joints is the whole of it, each joint after its parent and by the
 * name of its item. A group between two joints is part of the joint below it, and what is above the
 * topmost joint is the skeleton's root. A joint of another skeleton is not there.
 **/
BOOST_AUTO_TEST_CASE(a_skeleton_is_the_joints_beneath_one) {
    const Leg leg;
    const Source source = Source::of(leg.held, { leg.toe->documentId() });
    const auto made = Translation::of(source);
    BOOST_REQUIRE(made.has_value());
    BOOST_REQUIRE_EQUAL(made->skeleton.joints.size(), 3U);
    BOOST_CHECK(made->items == std::vector<std::int64_t>({ leg.hip->documentId(), leg.knee->documentId(), leg.toe->documentId() }));
    BOOST_CHECK(same(made->skeleton.root, glm::scale(glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 0.0F, 0.0F)), glm::vec3(2.0F))));

    const std::vector<v3d::animation::Skeleton::Joint>& joints = made->skeleton.joints;
    BOOST_CHECK_EQUAL(joints[0].name, "Hip");
    BOOST_CHECK_EQUAL(joints[1].name, "Knee");
    BOOST_CHECK_EQUAL(joints[2].name, "Toe");
    BOOST_CHECK_EQUAL(joints[0].parent, -1);
    BOOST_CHECK_EQUAL(joints[1].parent, 0);
    BOOST_CHECK_EQUAL(joints[2].parent, 1);
    checkJoint(joints[0], glm::vec3(0.0F, 1.0F, 0.0F), glm::identity<glm::quat>(), glm::vec3(1.0F));
    checkJoint(joints[1], glm::vec3(0.0F, -2.0F, 3.0F), aboutZ(90.0F), glm::vec3(1.0F));
    checkJoint(joints[2], glm::vec3(1.0F, 0.0F, 0.0F), glm::identity<glm::quat>(), glm::vec3(1.0F, 0.5F, 1.0F));

    BOOST_CHECK_EQUAL(Source::of(leg.held, { leg.hip->documentId(), leg.other->documentId() }).joints.size(), 4U);
    BOOST_CHECK(Source::of(leg.held, { leg.rig->documentId() }).joints.empty());
}

/**
 * A pose holds each joint as it stands at the frame, from the joint above it. The items between
 * two joints and above the first carry the joints with them, and the source stays the same.
 **/
BOOST_AUTO_TEST_CASE(a_pose_is_the_joints_at_a_frame) {
    Leg leg;
    const auto made = Translation::of(Source::of(leg.held, { leg.hip->documentId() }));
    BOOST_REQUIRE(made.has_value());
    leg.hip->rotation(aboutZ(30.0F));
    leg.knee->placement({ .position = glm::vec3(0.5F, 0.0F, 0.0F), .rotation = aboutZ(-60.0F), .scale = glm::vec3(2.0F, 1.0F, 1.0F) });
    v3d::animation::Pose pose = made->pose(leg.held, leg.held.evaluate());
    BOOST_REQUIRE_EQUAL(pose.joints.size(), 3U);
    checkJoint(pose.joints[0], glm::vec3(0.0F, 1.0F, 0.0F), aboutZ(30.0F), glm::vec3(1.0F));
    checkJoint(pose.joints[1], glm::vec3(0.5F, -2.0F, 3.0F), aboutZ(30.0F), glm::vec3(2.0F, 1.0F, 1.0F));
    checkJoint(pose.joints[2], glm::vec3(1.0F, 0.0F, 0.0F), glm::identity<glm::quat>(), glm::vec3(1.0F, 0.5F, 1.0F));
    BOOST_CHECK(Source::of(leg.held, { leg.hip->documentId() }) == Source::of(leg.held, { leg.knee->documentId() }));

    // the rig goes 4 along x in the world, 2 in its own doubled space, and the spacer rises
    scene::Scene& held = leg.held;
    v3d::animation::Curve slide;
    slide.set(0.0F, 1.0F);
    slide.set(10.0F, 5.0F);
    BOOST_REQUIRE(held.curve(leg.rig->id(), "translation.x", slide));
    v3d::animation::Curve rise;
    rise.set(0.0F, 0.0F);
    rise.set(10.0F, 1.0F);
    BOOST_REQUIRE(held.curve(leg.spacer->id(), "translation.y", rise));
    const auto evaluation = held.evaluate(10.0F);
    pose = made->pose(held, evaluation);
    checkJoint(pose.joints[0], glm::vec3(2.0F, 1.0F, 0.0F), aboutZ(30.0F), glm::vec3(1.0F));
    checkJoint(pose.joints[1], glm::vec3(0.5F, -1.0F, 3.0F), aboutZ(30.0F), glm::vec3(2.0F, 1.0F, 1.0F));
    const std::vector<glm::mat4> found = worlds(made->skeleton, pose);
    BOOST_CHECK(same(found[0], evaluation.placed(leg.hip->id()).world));
    BOOST_CHECK(same(found[1], evaluation.placed(leg.knee->id()).world));
    BOOST_CHECK(same(found[2], evaluation.placed(leg.toe->id()).world));

    // a joint that has left the scene since is at its rest
    BOOST_REQUIRE(held.remove(leg.toe->id()));
    pose = made->pose(held, held.evaluate());
    checkJoint(pose.joints[2], glm::vec3(1.0F, 0.0F, 0.0F), glm::identity<glm::quat>(), glm::vec3(1.0F, 0.5F, 1.0F));
}

/**
 * A posed or keyed joint leaves the source as it was. Another rest, another name, another parent
 * and a move of what is between two joints each make another.
 **/
BOOST_AUTO_TEST_CASE(a_source_changes_with_the_structure) {
    Leg leg;
    const auto read = [&leg]() { return Source::of(leg.held, { leg.hip->documentId() }); };
    Source last = read();
    const auto changed = [&]() {
        const Source now = read();
        const bool differs = now != last;
        last = now;
        return differs;
    };
    leg.knee->rotation(aboutZ(10.0F));
    BOOST_CHECK(!changed());
    leg.knee->rest({ .position = glm::vec3(0.0F, -2.5F, 0.0F) });
    BOOST_CHECK(changed());
    leg.knee->name("Shin");
    BOOST_CHECK(changed());
    leg.spacer->translation(glm::vec3(0.0F));
    BOOST_CHECK(changed());
    BOOST_REQUIRE(leg.held.parent(leg.toe->id(), leg.hip->id()));
    BOOST_CHECK(changed());
    BOOST_CHECK(!changed());
}

/**
 * Each bind gives its joint the matrix it has, and a joint bound at two poses is there twice, the
 * second where the first is.
 **/
BOOST_AUTO_TEST_CASE(each_bind_has_a_joint) {
    const Leg leg;
    Source source = Source::of(leg.held, { leg.hip->documentId() });
    const glm::mat4 first = glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 0.0F, 0.0F));
    const glm::mat4 second = glm::translate(glm::mat4(1.0F), glm::vec3(0.0F, 7.0F, 0.0F));
    source.binds = { { .item = leg.toe->documentId(), .matrix = first }, { .item = leg.knee->documentId(), .matrix = second },
        { .item = leg.toe->documentId(), .matrix = second } };
    const auto made = Translation::of(source);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK(made->bound == std::vector<std::uint16_t>({ 2, 1, 3 }));
    BOOST_REQUIRE_EQUAL(made->skeleton.joints.size(), 4U);
    BOOST_CHECK_EQUAL(made->items[3], leg.toe->documentId());
    BOOST_CHECK_EQUAL(made->skeleton.joints[3].parent, 2);
    BOOST_CHECK_EQUAL(made->skeleton.joints[3].name, "Toe");
    BOOST_CHECK(made->skeleton.joints[2].inverseBind == first);
    BOOST_CHECK(made->skeleton.joints[3].inverseBind == second);
    BOOST_CHECK(made->skeleton.joints[0].inverseBind == glm::mat4(1.0F));
    leg.toe->rotation(aboutZ(45.0F));
    const std::vector<glm::mat4> found = worlds(made->skeleton, made->pose(leg.held, leg.held.evaluate()));
    BOOST_CHECK(same(found[3], found[2]));
    BOOST_CHECK(same(found[2], leg.held.evaluate().placed(leg.toe->id()).world));
}

/**
 * A point keeps its four greatest influences, which sum to one. One with none follows a joint made
 * of the mesh item, which is there only when a point needs it.
 **/
BOOST_AUTO_TEST_CASE(a_point_has_four_influences) {
    Leg leg;
    const boost::shared_ptr<Mesh> mesh = boost::make_shared<Mesh>(nullptr);
    mesh->name("Sock");
    leg.held.add(mesh);
    BOOST_REQUIRE(leg.held.parent(mesh->id(), leg.spacer->id()));
    mesh->translation(glm::vec3(0.0F, 0.0F, 1.0F));
    Skinned skinned;
    for (const boost::shared_ptr<Joint>& joint : { leg.toe, leg.hip, leg.knee }) {
        skinned.joints.push_back({ .item = joint->documentId() });
        skinned.joints.push_back({ .item = joint->documentId(), .matrix = glm::mat4(2.0F) });
    }
    skinned.influences = { { { .joint = 0, .weight = 0.1F }, { .joint = 1, .weight = 0.3F }, { .joint = 2, .weight = 0.4F }, { .joint = 3, .weight = 0.05F },
        { .joint = 5, .weight = 0.2F } }, { { .joint = 2, .weight = 0.5F } } };
    BOOST_CHECK_EQUAL(Source::of(leg.held, *mesh, skinned).joints.size(), 3U);

    skinned.influences.emplace_back();
    const auto made = Translation::of(Source::of(leg.held, *mesh, skinned));
    BOOST_REQUIRE(made.has_value());
    // the hip, the knee, the toe, the mesh, then the second of each in the order of the binds
    BOOST_CHECK(made->bound == std::vector<std::uint16_t>({ 2, 4, 0, 5, 1, 6, 3 }));
    BOOST_CHECK_EQUAL(made->items[3], mesh->documentId());
    BOOST_CHECK_EQUAL(made->skeleton.joints[3].parent, 0);
    checkJoint(made->skeleton.joints[3], glm::vec3(0.0F, 0.0F, 4.0F), glm::identity<glm::quat>(), glm::vec3(1.0F));

    const std::vector<v3d::model::Model::Influence> points = made->influences(skinned.influences);
    BOOST_REQUIRE_EQUAL(points.size(), 3U);
    BOOST_CHECK(points[0].joints == glm::u16vec4(2, 4, 0, 6));
    BOOST_CHECK_SMALL(glm::distance(points[0].weights, glm::vec4(0.1F, 0.3F, 0.4F, 0.2F)), CLOSE);
    BOOST_CHECK(points[1].joints == glm::u16vec4(0));
    BOOST_CHECK(points[1].weights == glm::vec4(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK(points[2].joints == glm::u16vec4(3, 0, 0, 0));
    BOOST_CHECK(points[2].weights == glm::vec4(1.0F, 0.0F, 0.0F, 0.0F));
}

/**
 * A joint before its parent, a bind of an item that is not a joint of the skeleton, and more joints
 * than an influence can name are refused.
 **/
BOOST_AUTO_TEST_CASE(what_an_engine_cannot_hold_is_refused) {
    BOOST_CHECK(!Translation::of({ .joints = { { .id = 2, .parent = 1, .name = "low" }, { .id = 1, .name = "high" } } }).has_value());
    BOOST_CHECK(!Translation::of({ .joints = { { .id = 1, .name = "high" } }, .binds = { { .item = 3 } } }).has_value());
    Source crowd;
    for (std::size_t each = 0; each <= std::numeric_limits<std::uint16_t>::max(); each++) {
        crowd.joints.push_back({ .id = static_cast<std::int64_t>(each) + 1 });
    }
    BOOST_CHECK(!Translation::of(crowd).has_value());
    crowd.joints.pop_back();
    BOOST_CHECK(Translation::of(crowd).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
