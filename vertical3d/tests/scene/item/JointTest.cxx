/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/brep/Primitives.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::item::Bone;
using v3d::editor::scene::item::Item;
using v3d::editor::scene::item::Joint;
using v3d::type::Transform;

bool near(const glm::mat4& first, const glm::mat4& second) {
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) {
            if (std::abs(first[column][row] - second[column][row]) > 1e-4F) {
                return false;
            }
        }
    }
    return true;
}

glm::quat turn(const glm::vec3& degrees) {
    return v3d::editor::scene::fromEuler(degrees, Item::Order::XYZ);
}

/**
 * Three joints, each beneath the last, at rests that are moved, turned and scaled.
 **/
std::vector<boost::shared_ptr<Joint>> chain(v3d::editor::scene::Scene* scene) {
    const std::vector<Transform> rests{ { .position = glm::vec3(0.5F, 1.0F, -2.0F), .rotation = turn(glm::vec3(0.0F, 90.0F, 0.0F)) },
        { .position = glm::vec3(1.0F, 0.0F, 0.0F), .rotation = turn(glm::vec3(20.0F, -30.0F, 70.0F)), .scale = glm::vec3(1.0F, 2.0F, 0.5F) },
        { .position = glm::vec3(0.75F, 0.25F, 0.0F), .rotation = turn(glm::vec3(-15.0F, 0.0F, 45.0F)) } };
    std::vector<boost::shared_ptr<Joint>> made;
    for (const Transform& rest : rests) {
        made.push_back(boost::make_shared<Joint>());
        made.back()->rest(rest);
        scene->add(made.back());
        if (made.size() > 1) {
            BOOST_REQUIRE(scene->parent(made.back()->id(), made[made.size() - 2]->id()));
        }
    }
    return made;
}

BOOST_AUTO_TEST_SUITE(joint_test)

/**
 * A new joint rests at its parent's origin, and its bone runs a length of 1 along +x.
 **/
BOOST_AUTO_TEST_CASE(a_new_joint_rests_at_its_parents_origin) {
    Joint joint;
    BOOST_CHECK(joint.kind() == Item::Kind::Joint);
    BOOST_CHECK_EQUAL(v3d::editor::scene::item::name(joint.kind()), "Joint");
    BOOST_CHECK(joint.rest().matrix() == glm::mat4(1.0F));
    BOOST_CHECK(joint.tip() == glm::vec3(1.0F, 0.0F, 0.0F));

    // each change to it is one a save has to write
    std::uint64_t last = joint.revision();
    const auto counted = [&joint, &last]() {
        const bool moved = joint.revision() > last;
        last = joint.revision();
        return moved;
    };
    joint.rest({ .position = glm::vec3(1.0F) });
    BOOST_CHECK(counted());
    joint.length(2.5F);
    BOOST_CHECK(counted());
    joint.axis(Joint::Axis::MinusZ);
    BOOST_CHECK(counted());
    BOOST_CHECK(joint.tip() == glm::vec3(0.0F, 0.0F, -2.5F));

    // each axis has a name of its own, which finds it again, and the tip is on it
    const std::vector<glm::vec3> tips{ { 2.5F, 0.0F, 0.0F }, { 0.0F, 2.5F, 0.0F }, { 0.0F, 0.0F, 2.5F }, { -2.5F, 0.0F, 0.0F },
        { 0.0F, -2.5F, 0.0F }, { 0.0F, 0.0F, -2.5F } };
    for (std::size_t each = 0; each < Joint::AXES.size(); each++) {
        joint.axis(Joint::AXES[each]);
        BOOST_CHECK(joint.tip() == tips[each]);
        BOOST_CHECK(v3d::editor::scene::item::axisNamed(v3d::editor::scene::item::name(Joint::AXES[each])) == Joint::AXES[each]);
    }
    BOOST_CHECK(!v3d::editor::scene::item::axisNamed("w").has_value());

    // a joint is a bone, and a mesh is not
    v3d::editor::scene::item::Mesh mesh(v3d::brep::cube());
    BOOST_CHECK(v3d::editor::scene::item::asBone(&joint) == &joint);
    BOOST_CHECK(v3d::editor::scene::item::asBone(&mesh) == nullptr);
    BOOST_CHECK(v3d::editor::scene::item::asBone(nullptr) == nullptr);
}

/**
 * A rest is measured part by part, so a pose of nothing is the rest, and the angles of a joint
 * start from zero there. From a rest turned a quarter about y, a swing of 10 degrees about z is a
 * swing about z.
 **/
BOOST_AUTO_TEST_CASE(a_pose_is_measured_from_the_rest_part_by_part) {
    const Transform rest{ .position = glm::vec3(1.0F, 2.0F, 3.0F), .rotation = turn(glm::vec3(0.0F, 90.0F, 0.0F)), .scale = glm::vec3(2.0F, 1.0F, 4.0F) };
    BOOST_CHECK(near(v3d::editor::scene::item::posed(rest, {}).matrix(), rest.matrix()));

    const Transform own{ .position = glm::vec3(0.5F, 0.0F, -1.0F), .rotation = turn(glm::vec3(0.0F, 0.0F, 10.0F)), .scale = glm::vec3(3.0F, 0.0F, 0.5F) };
    const Transform stands = v3d::editor::scene::item::posed(rest, own);
    BOOST_CHECK(stands.position == glm::vec3(1.5F, 2.0F, 2.0F));
    BOOST_CHECK(stands.scale == glm::vec3(6.0F, 0.0F, 2.0F));
    const glm::vec3 absolute = v3d::editor::scene::eulerNear(stands.rotation, glm::vec3(90.0F, 80.0F, 90.0F), Item::Order::XYZ);
    BOOST_CHECK_SMALL(glm::distance(absolute, glm::vec3(90.0F, 80.0F, 90.0F)), 0.01F);

    // the placement and the rest are each found back from where the joint stands
    BOOST_CHECK(near(v3d::editor::scene::item::fromRest(rest, stands).matrix(), own.matrix()));
    const Transform found = v3d::editor::scene::item::restFor({ .scale = glm::vec3(7.0F) }, own, stands);
    BOOST_CHECK(near(glm::translate(glm::mat4(1.0F), found.position) * glm::mat4_cast(found.rotation),
        glm::translate(glm::mat4(1.0F), rest.position) * glm::mat4_cast(rest.rotation)));
    // no rest scale gives the zero the placement holds on y, so the rest keeps its own there
    BOOST_CHECK(found.scale == glm::vec3(2.0F, 7.0F, 4.0F));
}

BOOST_AUTO_TEST_CASE(a_rest_scaled_to_zero_is_refused) {
    BOOST_CHECK(Bone::valid(Transform()));
    BOOST_CHECK(Bone::valid({ .scale = glm::vec3(-1.0F, 1.0F, 1.0F) }));
    BOOST_CHECK(!Bone::valid({ .scale = glm::vec3(1.0F, 0.0F, 1.0F) }));
    BOOST_CHECK(!Bone::valid({ .position = glm::vec3(0.0F, std::numeric_limits<float>::infinity(), 0.0F) }));
    BOOST_CHECK(!Bone::valid({ .rotation = glm::quat(0.0F, 0.0F, 0.0F, 0.0F) }));
    BOOST_CHECK(Bone::valid(0.0F));
    BOOST_CHECK(!Bone::valid(-1.0F));
    BOOST_CHECK(!Bone::valid(std::numeric_limits<float>::quiet_NaN()));

    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<Joint> joint = boost::make_shared<Joint>();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    scene.add(joint);
    scene.add(mesh);
    BOOST_CHECK(!scene.rest(joint->id(), { .rest = { .scale = glm::vec3(0.0F) }, .placement = {} }));
    BOOST_CHECK(joint->rest().scale == glm::vec3(1.0F));
    BOOST_CHECK(!scene.rest(mesh->id(), { .rest = {}, .placement = {} }));
    BOOST_CHECK(!scene.resting(mesh->id()).has_value());
}

/**
 * A posed chain stands where the engine's skeleton puts it, in each rotation order, whether its
 * pose is held or keyed.
 **/
BOOST_AUTO_TEST_CASE(a_posed_chain_stands_where_the_engines_skeleton_does) {
    const std::vector<glm::vec3> angles{ { 25.0F, -40.0F, 110.0F }, { -70.0F, 15.0F, 35.0F }, { 5.0F, 60.0F, -20.0F } };
    const glm::vec3 moved(0.25F, -0.5F, 1.0F);
    const glm::vec3 scaled(1.0F, 1.5F, 0.75F);
    for (const Item::Order order : Item::ORDERS) {
        for (const bool keyed : { false, true }) {
            BOOST_TEST_CONTEXT(v3d::editor::scene::item::name(order) << (keyed ? " keyed" : " held")) {
                v3d::editor::scene::Scene scene;
                const std::vector<boost::shared_ptr<Joint>> joints = chain(&scene);
                v3d::animation::Skeleton skeleton;
                v3d::animation::Pose pose;
                for (std::size_t each = 0; each < joints.size(); each++) {
                    Joint& joint = *joints[each];
                    joint.order(order);
                    if (keyed) {
                        const char* const axes[3] = { "x", "y", "z" };
                        for (int axis = 0; axis < 3; axis++) {
                            for (const auto& [part, value] : { std::pair("translation.", moved[axis]), std::pair("rotation.", angles[each][axis]),
                                std::pair("scale.", scaled[axis]) }) {
                                v3d::animation::Curve curve;
                                curve.set(5.0F, value);
                                BOOST_REQUIRE(scene.curve(joint.id(), std::string(part) + axes[axis], curve));
                            }
                        }
                    } else {
                        joint.placement({ .position = moved, .rotation = v3d::editor::scene::fromEuler(angles[each], order), .scale = scaled });
                    }
                    const Transform& rest = joint.rest();
                    skeleton.joints.push_back({ .name = joint.name(), .parent = static_cast<int32_t>(each) - 1, .translation = rest.position,
                        .rotation = rest.rotation, .scale = rest.scale });
                    pose.joints.push_back({ .translation = rest.position + moved,
                        .rotation = rest.rotation * v3d::editor::scene::fromEuler(angles[each], order), .scale = rest.scale * scaled });
                }
                std::vector<glm::mat4> worlds;
                v3d::animation::palette(skeleton, pose, &worlds);
                const v3d::editor::scene::evaluation::Evaluation evaluation = scene.evaluate(5.0F);
                for (std::size_t each = 0; each < joints.size(); each++) {
                    BOOST_CHECK(near(evaluation.placed(joints[each]->id()).world, worlds[each]));
                }
            }
        }
    }
}

/**
 * Any item may be a joint's parent, and a joint any item's.
 **/
BOOST_AUTO_TEST_CASE(a_joint_holds_and_is_held_by_any_item) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> body = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> hat = boost::make_shared<v3d::editor::scene::item::Mesh>(v3d::brep::cube());
    const boost::shared_ptr<Joint> head = boost::make_shared<Joint>();
    body->translation(glm::vec3(10.0F, 0.0F, 0.0F));
    head->rest({ .position = glm::vec3(0.0F, 3.0F, 0.0F), .rotation = turn(glm::vec3(0.0F, 0.0F, 90.0F)) });
    hat->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    scene.add(body);
    scene.add(head);
    scene.add(hat);
    BOOST_REQUIRE(scene.parent(head->id(), body->id()));
    BOOST_REQUIRE(scene.parent(hat->id(), head->id()));
    const auto stands = [&scene, &hat]() { return glm::vec3(scene.evaluate().placed(hat->id()).world[3]); };
    BOOST_CHECK_SMALL(glm::distance(stands(), glm::vec3(10.0F, 4.0F, 0.0F)), 1e-5F);

    // a change of rest is seen by the next evaluation, and so is a pose
    head->rest({ .position = glm::vec3(0.0F, 5.0F, 0.0F) });
    BOOST_CHECK_SMALL(glm::distance(stands(), glm::vec3(11.0F, 5.0F, 0.0F)), 1e-5F);
    head->rotation(turn(glm::vec3(0.0F, 0.0F, 90.0F)));
    BOOST_CHECK_SMALL(glm::distance(stands(), glm::vec3(10.0F, 6.0F, 0.0F)), 1e-5F);
}

/**
 * A change of rest carries the joint's keys with it.
 **/
BOOST_AUTO_TEST_CASE(keys_follow_a_changed_rest) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<Joint> joint = boost::make_shared<Joint>();
    scene.add(joint);
    v3d::animation::Curve curve;
    curve.set(0.0F, 0.0F);
    curve.set(10.0F, 2.0F);
    BOOST_REQUIRE(scene.curve(joint->id(), "translation.x", curve));
    const auto stands = [&](float frame) { return scene.evaluate(frame).placed(joint->id()).world[3].x; };
    BOOST_CHECK_CLOSE(stands(10.0F), 2.0F, 0.001);
    joint->rest({ .position = glm::vec3(5.0F, 0.0F, 0.0F) });
    BOOST_CHECK_CLOSE(stands(0.0F), 5.0F, 0.001);
    BOOST_CHECK_CLOSE(stands(10.0F), 7.0F, 0.001);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
