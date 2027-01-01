/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Topology.h>
#include <api/animation/Curve.h>
#include <api/brep/Vertex.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/Vertex.h>
#include <vertical3d/src/manipulator/Motion.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::manipulator::Target;
using v3d::editor::scene::item::Mesh;
using v3d::editor::selection::SelectMask;

/**
 * Where items with no parent are, as the scene's evaluation would place them.
 **/
template <typename T>
v3d::editor::scene::evaluation::Evaluation unparented(const std::vector<boost::shared_ptr<T>>& items) {
    v3d::editor::scene::evaluation::Evaluation evaluation;
    for (const boost::shared_ptr<T>& item : items) {
        evaluation.place(item->id(), { .local = item->matrix(), .world = item->matrix() });
    }
    return evaluation;
}

/**
 * The index of the cube's vertex at a corner, or INVALID_ID.
 **/
v3d::brep::Index corner(const v3d::brep::BRep& mesh, const glm::vec3& point) {
    for (v3d::brep::Index id = 0; id < mesh.vertexCount(); id++) {
        if (glm::distance(mesh.vertex(id)->point(), point) < 0.0001F) {
            return id;
        }
    }
    return v3d::brep::INVALID_ID;
}

/**
 * The index of the cube's face whose every corner has z of -0.5, which faces the front view.
 **/
v3d::brep::Index frontFace(const v3d::brep::BRep& mesh) {
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        bool front = true;
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, face)) {
            front = front && mesh.vertex(mesh.edge(edge)->vertex())->point().z < -0.49F;
        }
        if (front) {
            return face;
        }
    }
    return v3d::brep::INVALID_ID;
}

/**
 * The half edge that runs between two vertices, or INVALID_ID.
 **/
v3d::brep::Index edgeBetween(const v3d::brep::BRep& mesh, v3d::brep::Index from, v3d::brep::Index to) {
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, face);
        for (std::size_t entry = 0; entry < loop.size(); entry++) {
            const v3d::brep::Index start = mesh.edge(loop[(entry + loop.size() - 1) % loop.size()])->vertex();
            if (start == from && mesh.edge(loop[entry])->vertex() == to) {
                return loop[entry];
            }
        }
    }
    return v3d::brep::INVALID_ID;
}

/**
 * One item holding one open Bezier curve of three points along x, each with handles a quarter
 * unit to either side along x as well. The handles have the types given.
 **/
boost::shared_ptr<v3d::editor::scene::item::Curve> bezierItem(v3d::curve::Handle type) {
    v3d::curve::Bezier bezier;
    for (const float x : { 0.0F, 1.0F, 2.0F }) {
        bezier.points.push_back({ .position = { x, 0.0F, 0.0F }, .left = { x - 0.25F, 0.0F, 0.0F },
            .right = { x + 0.25F, 0.0F, 0.0F }, .leftType = type, .rightType = type });
    }
    const boost::shared_ptr<v3d::curve::Curves> curves = boost::make_shared<v3d::curve::Curves>();
    BOOST_REQUIRE(curves->add({ .shape = bezier }).has_value());
    return boost::make_shared<v3d::editor::scene::item::Curve>(curves);
}

/**
 * The points of the item's first curve, which bezierItem() made.
 **/
const std::vector<v3d::curve::BezierPoint>& bezierPoints(const v3d::editor::scene::item::Curve& item) {
    return std::get<v3d::curve::Bezier>(item.geometry()->curve(0).shape).points;
}

BOOST_AUTO_TEST_CASE(target_objects_test) {
    const boost::shared_ptr<Mesh> first = boost::make_shared<Mesh>(v3d::brep::cube());
    const boost::shared_ptr<Mesh> second = boost::make_shared<Mesh>(v3d::brep::cube());
    first->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    second->translation(glm::vec3(3.0F, 2.0F, 0.0F));

    const Target target = Target::objects({first, boost::shared_ptr<v3d::editor::scene::item::Item>(), second},
        unparented<v3d::editor::scene::item::Item>({first, second}));
    BOOST_CHECK_EQUAL(target.components(), false);
    BOOST_CHECK_EQUAL(target.items().size(), 2U);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(2.0F, 1.0F, 0.0F)), 0.0001F);

    BOOST_CHECK(Target().empty());
    BOOST_CHECK_SMALL(glm::length(Target().pivot()), 0.0001F);
}

BOOST_AUTO_TEST_CASE(target_components_test) {
    v3d::editor::scene::item::Components picked;
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());

    // nothing selected is nothing to move
    BOOST_CHECK(Target::components({cube}, SelectMask::Face, picked, unparented<Mesh>({cube})).empty());

    // a face brings its four corners, and every face but the opposite one touches them
    const v3d::brep::Index face = frontFace(*cube->geometry());
    BOOST_REQUIRE(face != v3d::brep::INVALID_ID);
    picked.select(cube->id(), v3d::editor::scene::item::Component::Face, face, true);
    const Target faces = Target::components({cube}, SelectMask::Face, picked, unparented<Mesh>({cube}));
    BOOST_REQUIRE_EQUAL(faces.parts().size(), 1U);
    BOOST_CHECK_EQUAL(faces.parts()[0].vertices.size(), 4U);
    BOOST_CHECK_EQUAL(faces.parts()[0].faces.size(), 5U);
    BOOST_CHECK_SMALL(glm::distance(faces.pivot(), glm::vec3(0.0F, 0.0F, -0.5F)), 0.0001F);
    picked.clear();

    // two edges that share a corner bring three vertices, the shared one once
    const v3d::brep::Index low = corner(*cube->geometry(), glm::vec3(-0.5F, -0.5F, -0.5F));
    const v3d::brep::Index right = corner(*cube->geometry(), glm::vec3(0.5F, -0.5F, -0.5F));
    const v3d::brep::Index up = corner(*cube->geometry(), glm::vec3(-0.5F, 0.5F, -0.5F));
    const v3d::brep::Index along = edgeBetween(*cube->geometry(), low, right);
    const v3d::brep::Index across = edgeBetween(*cube->geometry(), up, low);
    BOOST_REQUIRE(along != v3d::brep::INVALID_ID);
    BOOST_REQUIRE(across != v3d::brep::INVALID_ID);
    picked.select(cube->id(), v3d::editor::scene::item::Component::Edge, along, true);
    picked.select(cube->id(), v3d::editor::scene::item::Component::Edge, across, true);
    const Target edges = Target::components({cube}, SelectMask::Edge, picked, unparented<Mesh>({cube}));
    const std::vector<v3d::brep::Index> expected = {low, right, up};
    std::vector<v3d::brep::Index> sorted = expected;
    std::sort(sorted.begin(), sorted.end());
    BOOST_CHECK_EQUAL_COLLECTIONS(edges.parts()[0].vertices.begin(), edges.parts()[0].vertices.end(),
        sorted.begin(), sorted.end());
}

BOOST_AUTO_TEST_CASE(target_components_span_objects_test) {
    v3d::editor::scene::item::Components picked;
    const boost::shared_ptr<Mesh> first = boost::make_shared<Mesh>(v3d::brep::cube());
    const boost::shared_ptr<Mesh> second = boost::make_shared<Mesh>(v3d::brep::cube());
    second->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    picked.select(first->id(), v3d::editor::scene::item::Component::Vertex, corner(*first->geometry(), glm::vec3(0.5F, 0.5F, 0.5F)), true);
    picked.select(second->id(), v3d::editor::scene::item::Component::Vertex, corner(*second->geometry(), glm::vec3(0.5F, 0.5F, 0.5F)), true);

    // the pivot is the mean of the vertices in world space, across both objects
    const Target target = Target::components({first, second}, SelectMask::Vertex, picked, unparented<Mesh>({first, second}));
    BOOST_CHECK_EQUAL(target.parts().size(), 2U);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(2.5F, 0.5F, 0.5F)), 0.0001F);

    // the scene's selection makes the same target under the mask, and objects in object mode
    v3d::editor::scene::Scene scene;
    first->selected(true);
    second->selected(true);
    scene.add(first);
    scene.add(second);
    scene.components() = picked;
    BOOST_CHECK_EQUAL(Target::selected(scene, SelectMask::Vertex).components(), true);
    BOOST_CHECK_EQUAL(Target::selected(scene, SelectMask::Vertex).parts().size(), 2U);
    BOOST_CHECK_EQUAL(Target::selected(scene, SelectMask::Object).components(), false);
}

BOOST_AUTO_TEST_CASE(target_move_components_test) {
    v3d::editor::scene::item::Components picked;
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    // the object is stretched along x, so a world offset is half as far in its own space
    cube->scale(glm::vec3(2.0F, 1.0F, 1.0F));
    const v3d::brep::Index low = corner(*cube->geometry(), glm::vec3(-0.5F, -0.5F, -0.5F));
    const v3d::brep::Index right = corner(*cube->geometry(), glm::vec3(0.5F, -0.5F, -0.5F));
    const v3d::brep::Index far = corner(*cube->geometry(), glm::vec3(0.5F, 0.5F, 0.5F));
    picked.select(cube->id(), v3d::editor::scene::item::Component::Edge, edgeBetween(*cube->geometry(), low, right), true);
    picked.select(cube->id(), v3d::editor::scene::item::Component::Edge, edgeBetween(*cube->geometry(), right, corner(*cube->geometry(), glm::vec3(0.5F, 0.5F, -0.5F))), true);

    Target target = Target::components({cube}, SelectMask::Edge, picked, unparented<Mesh>({cube}));
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(1.0F, 0.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));

    // the shared corner moves once, and the transform is left alone
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->vertex(right)->point(), glm::vec3(1.0F, -0.5F, -0.5F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->vertex(low)->point(), glm::vec3(0.0F, -0.5F, -0.5F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->vertex(far)->point(), glm::vec3(0.5F, 0.5F, 0.5F)), 0.0001F);
    BOOST_CHECK(cube->scale() == glm::vec3(2.0F, 1.0F, 1.0F));
    BOOST_CHECK(cube->translation() == glm::vec3(0.0F));

    // every face round a moved corner has its normal from its points again
    for (const v3d::brep::Index face : target.parts()[0].faces) {
        BOOST_CHECK_SMALL(glm::distance(cube->geometry()->face(face)->normal(), v3d::brep::newellNormal(*cube->geometry(), face)), 0.0001F);
    }
}

BOOST_AUTO_TEST_CASE(target_turn_components_test) {
    v3d::editor::scene::item::Components picked;
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    const v3d::brep::Index face = frontFace(*cube->geometry());
    picked.select(cube->id(), v3d::editor::scene::item::Component::Face, face, true);
    const v3d::brep::Index right = corner(*cube->geometry(), glm::vec3(0.5F, -0.5F, -0.5F));
    const v3d::brep::Index back = corner(*cube->geometry(), glm::vec3(0.5F, -0.5F, 0.5F));
    Target target = Target::components({cube}, SelectMask::Face, picked, unparented<Mesh>({cube}));

    // a quarter turn about z turns the face about its own middle, so it stays in its plane
    // and each corner moves round to the next
    v3d::editor::manipulator::Motion motion;
    motion.turn = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F));
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->vertex(right)->point(), glm::vec3(0.5F, 0.5F, -0.5F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->vertex(back)->point(), glm::vec3(0.5F, -0.5F, 0.5F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->face(face)->normal(), glm::vec3(0.0F, 0.0F, -1.0F)), 0.0001F);

    // a stretch past zero stops at the floor rather than turning the face inside out
    motion = v3d::editor::manipulator::Motion();
    motion.stretch = glm::vec3(-3.0F, 1.0F, 1.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->face(face)->normal(), glm::vec3(0.0F, 0.0F, -1.0F)), 0.0001F);
}

BOOST_AUTO_TEST_CASE(target_mask_kinds_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    light->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    cube->selected(true);
    light->selected(true);
    scene.add(cube);
    scene.add(light);

    // the object mask moves both, and the light mask the light alone, at its own pivot
    BOOST_CHECK_EQUAL(Target::selected(scene, SelectMask::Object).items().size(), 2U);
    const Target lights = Target::selected(scene, SelectMask::Light);
    BOOST_REQUIRE_EQUAL(lights.items().size(), 1U);
    BOOST_CHECK(lights.items()[0] == light);
    BOOST_CHECK_SMALL(glm::distance(lights.pivot(), glm::vec3(4.0F, 0.0F, 0.0F)), 0.0001F);
    BOOST_CHECK(Target::selected(scene, SelectMask::Camera).empty());
}

BOOST_AUTO_TEST_CASE(target_move_counts_a_change_test) {
    v3d::editor::scene::item::Components picked;
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    picked.select(cube->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
    Target target = Target::components({cube}, SelectMask::Vertex, picked, unparented<Mesh>({cube}));

    // a component move changes the mesh's parts in place, and counts it, so a save sees it
    const std::uint64_t before = cube->revision();
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(1.0F, 0.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_GT(cube->revision(), before);
    // so does putting a shape back, which a vertex command's undo and redo do
    const v3d::editor::command::Vertex::Shape shape = v3d::editor::command::Vertex::Shape::of(target.parts()[0]);
    const std::uint64_t moved = cube->revision();
    shape.applyTo(target.parts()[0]);
    BOOST_CHECK_GT(cube->revision(), moved);
}

BOOST_AUTO_TEST_CASE(target_beneath_a_parent_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    group->translation(glm::vec3(0.0F, 2.0F, 0.0F));
    group->rotation(glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F)));
    group->scale(glm::vec3(2.0F));
    light->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    scene.add(group);
    scene.add(light);
    scene.parent(light->id(), group->id());
    light->selected(true);

    // the pivot and the handles' axes are where the light is in the world
    Target target = Target::selected(scene, SelectMask::Light);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(0.0F, 4.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(target.axes() * glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F)), 0.0001F);

    // a move along world x moves the light that far in the world, which is half as far
    // along the group's turned y axis
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(1.0F, 0.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    const glm::vec3 moved(scene.evaluate().placed(light->id()).world[3]);
    BOOST_CHECK_SMALL(glm::distance(moved, glm::vec3(1.0F, 4.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(light->translation(), glm::vec3(1.0F, -0.5F, 0.0F)), 0.0001F);

    // a turn about world z turns the light about world z too
    motion = v3d::editor::manipulator::Motion();
    motion.turn = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F));
    Target again = Target::selected(scene, SelectMask::Light);
    again.move(motion, again.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    const glm::mat4 world = scene.evaluate().placed(light->id()).world;
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(world[3]), glm::vec3(1.0F, 4.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(glm::normalize(glm::vec3(world[0])), glm::vec3(-1.0F, 0.0F, 0.0F)), 0.0001F);
}

/**
 * A joint is moved, turned and scaled from where its rest and its pose put it. The motion changes
 * the joint's own numbers, which are measured from the rest, and leaves the rest alone. What is
 * beneath the joint goes with it.
 **/
BOOST_AUTO_TEST_CASE(target_poses_a_joint_test) {
    const glm::vec3 ALONG_X(1.0F, 0.0F, 0.0F);
    const glm::vec3 ALONG_Y(0.0F, 1.0F, 0.0F);
    const glm::vec3 ALONG_Z(0.0F, 0.0F, 1.0F);
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> joint = boost::make_shared<v3d::editor::scene::item::Joint>();
    const boost::shared_ptr<v3d::editor::scene::item::Joint> beneath = boost::make_shared<v3d::editor::scene::item::Joint>();
    group->translation(glm::vec3(0.0F, 2.0F, 0.0F));
    group->rotation(glm::angleAxis(glm::half_pi<float>(), ALONG_Z));
    group->scale(glm::vec3(2.0F));
    // mirrored on an axis, as a rest may be
    const v3d::type::Transform rest{ .position = glm::vec3(1.0F, 0.5F, 0.0F), .rotation = glm::angleAxis(glm::half_pi<float>(), ALONG_Y),
        .scale = glm::vec3(2.0F, 1.0F, -1.0F) };
    joint->rest(rest);
    joint->translation(glm::vec3(0.0F, 0.0F, 1.0F));
    joint->rotation(glm::angleAxis(0.5F, ALONG_Z));
    beneath->rest({ .position = ALONG_X });
    scene.add(group);
    scene.add(joint);
    scene.add(beneath);
    BOOST_REQUIRE(scene.parent(joint->id(), group->id()));
    BOOST_REQUIRE(scene.parent(beneath->id(), joint->id()));
    joint->selected(true);
    const auto world = [&scene](const boost::shared_ptr<v3d::editor::scene::item::Joint>& of) { return scene.evaluate().placed(of->id()).world; };
    const auto place = [&world](const boost::shared_ptr<v3d::editor::scene::item::Joint>& of) { return glm::vec3(world(of)[3]); };

    // the pivot is at the joint in the world, and the handles' x axis runs along the joint's own
    Target target = Target::selected(scene, SelectMask::Object);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), place(joint)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(target.axes() * ALONG_X, glm::normalize(glm::vec3(world(joint)[0]))), 0.0001F);

    // a move in the world goes into the joint's own numbers, along the group's turned and scaled
    // axes
    const glm::vec3 from = place(joint);
    const glm::vec3 under = place(beneath);
    v3d::editor::manipulator::Motion motion;
    motion.offset = ALONG_X;
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(place(joint), from + ALONG_X), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(place(beneath), under + ALONG_X), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), from + ALONG_X), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(joint->translation(), glm::vec3(0.0F, -0.5F, 1.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(joint->scale(), glm::vec3(1.0F)), 0.0001F);

    // a turn about the pivot turns the joint in the world, and swings the one beneath it round
    const glm::vec3 pivot = target.pivot();
    const glm::vec3 arm = place(beneath) - pivot;
    const glm::vec3 along(world(joint)[0]);
    motion = v3d::editor::manipulator::Motion();
    motion.turn = glm::angleAxis(0.75F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F)));
    target.move(motion, pivot, glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(place(joint), pivot), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(world(joint)[0]), motion.turn * along), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(place(beneath), pivot + (motion.turn * arm)), 0.0001F);

    // a stretch multiplies the joint's own scale, and the rest is as it was throughout
    motion = v3d::editor::manipulator::Motion();
    motion.stretch = glm::vec3(1.0F, 3.0F, 1.5F);
    target.move(motion, pivot, target.axes());
    BOOST_CHECK_SMALL(glm::distance(joint->scale(), motion.stretch), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(place(joint), pivot), 0.0001F);
    BOOST_CHECK(joint->rest().matrix() == rest.matrix());
}

/**
 * A move and a turn leave the scale an item holds, mirrored, small or none. A stretch keeps the
 * sign of each scale and keeps its size at the least or above it, on the axes it stretches alone.
 **/
BOOST_AUTO_TEST_CASE(target_keeps_a_mirrored_scale_test) {
    const glm::vec3 held(-1.0F, 0.001F, 0.0F);
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    cube->scale(held);
    Target target = Target::objects({ cube }, unparented<Mesh>({ cube }));
    const glm::quat straight(1.0F, 0.0F, 0.0F, 0.0F);

    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(1.0F, 2.0F, 3.0F);
    target.move(motion, target.pivot(), straight);
    BOOST_CHECK(cube->scale() == held);
    BOOST_CHECK_SMALL(glm::distance(cube->translation(), motion.offset), 0.0001F);

    motion = v3d::editor::manipulator::Motion();
    motion.turn = glm::angleAxis(0.5F, glm::vec3(0.0F, 0.0F, 1.0F));
    target.move(motion, target.pivot(), straight);
    BOOST_CHECK(cube->scale() == held);

    motion = v3d::editor::manipulator::Motion();
    motion.stretch = glm::vec3(2.0F, 1.0F, 1.0F);
    target.move(motion, target.pivot(), straight);
    BOOST_CHECK(cube->scale() == glm::vec3(-2.0F, held.y, held.z));

    // past the pivot, a stretch stops at the least on the side the scale was
    motion.stretch = glm::vec3(-3.0F, 2.0F, 1.0F);
    target.move(motion, target.pivot(), straight);
    BOOST_CHECK(cube->scale() == glm::vec3(-Target::minimum, Target::minimum, held.z));
}

/**
 * Beneath a parent mirrored on any axes, a turn in the world turns the item in the world the same
 * way. The handles' axes run along the item's own, so a turn about one of them leaves the item's
 * axis of that name in place.
 **/
BOOST_AUTO_TEST_CASE(target_turns_beneath_a_mirrored_parent_test) {
    const glm::vec3 mirrors[] = { glm::vec3(-1.0F, 1.0F, 1.0F), glm::vec3(1.0F, -1.0F, 1.0F), glm::vec3(1.0F, 1.0F, -1.0F), glm::vec3(-1.0F) };
    const boost::shared_ptr<v3d::editor::scene::item::Joint> joint = boost::make_shared<v3d::editor::scene::item::Joint>();
    joint->rest({ .position = glm::vec3(0.5F, 0.0F, 0.0F), .rotation = glm::angleAxis(0.6F, glm::normalize(glm::vec3(2.0F, -1.0F, 1.0F))) });
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item :
        { boost::shared_ptr<v3d::editor::scene::item::Item>(boost::make_shared<Mesh>(v3d::brep::cube())), boost::shared_ptr<v3d::editor::scene::item::Item>(joint) }) {
        v3d::editor::scene::Scene scene;
        const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
        group->translation(glm::vec3(1.0F, 2.0F, 3.0F));
        group->rotation(glm::angleAxis(0.8F, glm::normalize(glm::vec3(1.0F, 3.0F, -2.0F))));
        item->translation(glm::vec3(0.5F, -1.0F, 0.25F));
        item->rotation(glm::angleAxis(0.5F, glm::normalize(glm::vec3(-1.0F, 1.0F, 2.0F))));
        scene.add(group);
        scene.add(item);
        BOOST_REQUIRE(scene.parent(item->id(), group->id()));
        item->selected(true);
        for (const glm::vec3& mirror : mirrors) {
            BOOST_TEST_CONTEXT(item->name() << " beneath a scale of " << mirror.x << ", " << mirror.y << ", " << mirror.z) {
                group->scale(2.0F * mirror);
                const auto world = [&scene, &item]() { return glm::mat3(scene.evaluate().placed(item->id()).world); };
                Target target = Target::selected(scene, SelectMask::Object);
                const glm::vec3 pivot = target.pivot();
                v3d::editor::manipulator::Motion motion;
                motion.turn = glm::angleAxis(0.75F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F)));
                const glm::mat3 wanted = glm::mat3_cast(motion.turn) * world();
                target.move(motion, pivot, glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
                const glm::mat3 turned = world();
                for (int axis = 0; axis < 3; axis++) {
                    BOOST_CHECK_SMALL(glm::distance(turned[axis], wanted[axis]), 0.0001F);
                }
                BOOST_CHECK_SMALL(glm::distance(target.pivot(), pivot), 0.0001F);

                for (int axis = 0; axis < 3; axis++) {
                    const glm::vec3 own = world()[axis];
                    const glm::vec3 handle = glm::mat3_cast(target.axes())[axis];
                    BOOST_CHECK_SMALL(glm::length(glm::cross(handle, glm::normalize(own))), 0.0001F);
                    motion.turn = glm::angleAxis(0.75F, handle);
                    target.move(motion, pivot, target.axes());
                    BOOST_CHECK_SMALL(glm::distance(world()[axis], own), 0.0001F);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(target_starts_where_shown_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Light> light = boost::make_shared<v3d::editor::scene::item::Light>();
    scene.add(light);
    v3d::animation::Curve curve;
    curve.set(1.0F, 4.0F);
    scene.curve(light->id(), "translation.x", curve);
    scene.frame(1);
    light->selected(true);

    // a curve puts the light at x 4, though it holds 0, and the handles are where it is shown
    Target target = Target::selected(scene, SelectMask::Light);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(4.0F, 0.0F, 0.0F)), 0.0001F);

    // a drag moves it on from there, and the edit shows over the curve until the frame is set
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(0.0F, 1.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(4.0F, 1.0F, 0.0F)), 0.0001F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(light->translation(), glm::vec3(4.0F, 2.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(scene.evaluate().placed(light->id()).world[3]), glm::vec3(4.0F, 2.0F, 0.0F)), 0.0001F);
}

BOOST_AUTO_TEST_CASE(target_moves_the_top_once_test) {
    v3d::editor::scene::Scene scene;
    const boost::shared_ptr<v3d::editor::scene::item::Group> group = boost::make_shared<v3d::editor::scene::item::Group>();
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    scene.add(group);
    scene.add(cube);
    scene.parent(cube->id(), group->id());
    group->selected(true);
    cube->selected(true);

    // an item selected with its parent moves with the parent, and not again by itself
    Target target = Target::selected(scene, SelectMask::Object);
    BOOST_REQUIRE_EQUAL(target.items().size(), 1U);
    BOOST_CHECK(target.items()[0] == group);
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(2.0F, 0.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK(cube->translation() == glm::vec3(0.0F));
    BOOST_CHECK_SMALL(glm::distance(glm::vec3(scene.evaluate().placed(cube->id()).world[3]), glm::vec3(2.0F, 0.0F, 0.0F)), 0.0001F);

    // a mask that takes only meshes moves the cube, its parent not being one it takes
    const Target meshes = Target::selected(scene, SelectMask::Mesh);
    BOOST_REQUIRE_EQUAL(meshes.items().size(), 1U);
    BOOST_CHECK(meshes.items()[0] == cube);
}

BOOST_AUTO_TEST_CASE(target_curve_points_test) {
    const boost::shared_ptr<v3d::editor::scene::item::Curve> item = bezierItem(v3d::curve::Handle::Free);
    item->translation(glm::vec3(0.0F, 0.0F, 3.0F));
    v3d::editor::scene::item::Components picked;
    picked.select(item->id(), v3d::editor::scene::item::Component::Vertex, 1, true);

    // the handle mask does not move a selected point, and the vertex mask does
    BOOST_CHECK(Target::components({item}, SelectMask::Handle, picked, unparented<v3d::editor::scene::item::Curve>({item})).empty());
    Target target = Target::components({item}, SelectMask::Vertex, picked, unparented<v3d::editor::scene::item::Curve>({item}));
    BOOST_REQUIRE_EQUAL(target.curves().size(), 1U);
    BOOST_CHECK(target.components());
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(1.0F, 0.0F, 3.0F)), 0.0001F);

    // a point carries its handles with it, and the curve's placement is left alone
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(0.0F, 1.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    const v3d::curve::BezierPoint& moved = bezierPoints(*item)[1];
    BOOST_CHECK_SMALL(glm::distance(moved.position, glm::vec3(1.0F, 1.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(moved.left, glm::vec3(0.75F, 1.0F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(moved.right, glm::vec3(1.25F, 1.0F, 0.0F)), 0.0001F);
    BOOST_CHECK(bezierPoints(*item)[0].position == glm::vec3(0.0F));
    BOOST_CHECK(item->translation() == glm::vec3(0.0F, 0.0F, 3.0F));

    // a turn about the point turns its handles round it
    motion = v3d::editor::manipulator::Motion();
    motion.turn = glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F));
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(bezierPoints(*item)[1].right, glm::vec3(1.0F, 1.25F, 0.0F)), 0.0001F);
}

BOOST_AUTO_TEST_CASE(target_curve_handles_test) {
    const boost::shared_ptr<v3d::editor::scene::item::Curve> item = bezierItem(v3d::curve::Handle::Aligned);
    v3d::editor::scene::item::Components picked;
    // the middle point's right handle
    picked.select(item->id(), v3d::editor::scene::item::Component::Handle, 3, true);
    Target target = Target::components({item}, SelectMask::Handle, picked, unparented<v3d::editor::scene::item::Curve>({item}));
    BOOST_REQUIRE(!target.empty());
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(1.25F, 0.0F, 0.0F)), 0.0001F);

    // the handle moves alone, and the point's other aligned handle turns to stay in line
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(-0.25F, 0.25F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    const v3d::curve::BezierPoint& point = bezierPoints(*item)[1];
    BOOST_CHECK(point.position == glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(point.right, glm::vec3(1.0F, 0.25F, 0.0F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(point.left, glm::vec3(1.0F, -0.25F, 0.0F)), 0.0001F);
}

BOOST_AUTO_TEST_CASE(target_curve_retypes_a_handle_test) {
    const boost::shared_ptr<v3d::editor::scene::item::Curve> item = bezierItem(v3d::curve::Handle::Automatic);
    v3d::editor::scene::item::Components picked;
    picked.select(item->id(), v3d::editor::scene::item::Component::Handle, 3, true);
    Target target = Target::components({item}, SelectMask::Handle, picked, unparented<v3d::editor::scene::item::Curve>({item}));

    // a moved automatic handle stays where it is put, and so does its partner
    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(0.0F, 0.5F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK(bezierPoints(*item)[1].rightType == v3d::curve::Handle::Aligned);
    BOOST_CHECK(bezierPoints(*item)[1].leftType == v3d::curve::Handle::Aligned);
    BOOST_CHECK(bezierPoints(*item)[0].rightType == v3d::curve::Handle::Automatic);
}

BOOST_AUTO_TEST_CASE(target_meshes_and_curves_test) {
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    const boost::shared_ptr<v3d::editor::scene::item::Curve> item = bezierItem(v3d::curve::Handle::Free);
    v3d::editor::scene::item::Components picked;
    picked.select(cube->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
    picked.select(item->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
    v3d::editor::scene::evaluation::Evaluation evaluation;
    evaluation.place(cube->id(), { .local = cube->matrix(), .world = cube->matrix() });
    evaluation.place(item->id(), { .local = item->matrix(), .world = item->matrix() });

    // one target moves the parts of both, and lists the mesh first
    const Target target = Target::components({item, cube}, SelectMask::Vertex, picked, evaluation);
    BOOST_REQUIRE_EQUAL(target.items().size(), 2U);
    BOOST_CHECK(target.items()[0] == cube);
    BOOST_CHECK_EQUAL(target.parts().size(), 1U);
    BOOST_CHECK_EQUAL(target.curves().size(), 1U);
}

/**
 * Two meshes on one geometry, as an import makes of two nodes on one mesh, with the same vertex
 * selected in each. The vertex moves once, as the first mesh places it.
 **/
BOOST_AUTO_TEST_CASE(target_shared_geometry_test) {
    const boost::shared_ptr<v3d::brep::BRep> geometry = v3d::brep::cube();
    const boost::shared_ptr<Mesh> first = boost::make_shared<Mesh>(geometry);
    const boost::shared_ptr<Mesh> second = boost::make_shared<Mesh>(geometry);
    second->translation(glm::vec3(4.0F, 0.0F, 0.0F));
    const v3d::brep::Index vertex = corner(*geometry, glm::vec3(0.5F, 0.5F, 0.5F));
    v3d::editor::scene::item::Components picked;
    picked.select(first->id(), v3d::editor::scene::item::Component::Vertex, vertex, true);
    picked.select(second->id(), v3d::editor::scene::item::Component::Vertex, vertex, true);

    Target target = Target::components({first, second}, SelectMask::Vertex, picked, unparented<Mesh>({first, second}));
    BOOST_CHECK_EQUAL(target.parts().size(), 1U);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(0.5F, 0.5F, 0.5F)), 0.0001F);

    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(1.0F, 0.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(geometry->vertex(vertex)->point(), glm::vec3(1.5F, 0.5F, 0.5F)), 0.0001F);
}

/**
 * The parts of a deformed mesh are moved where the geometry it holds has them, and what the item
 * shows follows. A whole item keeps its pivot whatever its deformers do.
 **/
BOOST_AUTO_TEST_CASE(target_deformed_mesh_test) {
    const boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    v3d::editor::scene::Scene scene;
    scene.add(cube);
    cube->selected(true);
    BOOST_REQUIRE(scene.deformers(cube->id(), v3d::editor::test::offset(1, 2.0F)));
    BOOST_CHECK_SMALL(glm::length(Target::selected(scene, SelectMask::Object).pivot()), 0.0001F);

    const v3d::brep::Index vertex = corner(*cube->geometry(), glm::vec3(0.5F, 0.5F, 0.5F));
    scene.components().select(cube->id(), v3d::editor::scene::item::Component::Vertex, vertex, true);
    Target target = Target::selected(scene, SelectMask::Vertex);
    BOOST_CHECK_SMALL(glm::distance(target.pivot(), glm::vec3(0.5F, 0.5F, 0.5F)), 0.0001F);

    v3d::editor::manipulator::Motion motion;
    motion.offset = glm::vec3(0.0F, 1.0F, 0.0F);
    target.move(motion, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK_SMALL(glm::distance(cube->geometry()->vertex(vertex)->point(), glm::vec3(0.5F, 1.5F, 0.5F)), 0.0001F);
    BOOST_CHECK_SMALL(glm::distance(scene.evaluate().shape(*cube).geometry->vertex(vertex)->point(), glm::vec3(2.5F, 1.5F, 0.5F)), 0.0001F);
}

};  // namespace
