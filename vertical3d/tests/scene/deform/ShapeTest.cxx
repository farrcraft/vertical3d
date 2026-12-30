/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Primitives.h>
#include <api/brep/Slots.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::evaluation::Evaluation;
using v3d::editor::scene::evaluation::Evaluator;
using v3d::editor::scene::evaluation::Shape;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using v3d::editor::test::Offset;
using v3d::editor::test::offset;
using v3d::editor::test::Turn;

/**
 * A scene holding one cube.
 **/
struct Bench {
    Bench() {
        scene.add(cube);
    }

    /** The cube's shape at a frame. **/
    Shape shape(float frame) const {
        return scene.evaluate(frame).shape(*cube);
    }

    /** The first point of the cube's shape at a frame, less the one the cube holds. **/
    glm::vec3 moved(float frame) const {
        return shape(frame).geometry->vertex(0)->point() - cube->geometry()->vertex(0)->point();
    }

    /** Drive a number of the cube's along a line from frame 1 to frame 11. **/
    void drive(const std::string& path, float from, float to) {
        v3d::animation::Curve curve;
        curve.set(1.0F, from);
        curve.set(11.0F, to);
        BOOST_REQUIRE(scene.curve(cube->id(), path, curve));
    }

    boost::shared_ptr<Mesh> cube = boost::make_shared<Mesh>(v3d::brep::cube());
    Scene scene;
};

/**
 * What an evaluator computed, by the names of the results.
 **/
std::set<std::string> computed(const Evaluator& evaluator) {
    std::set<std::string> found;
    for (const v3d::editor::scene::graph::Name& name : evaluator.computed()) {
        found.insert(name.value);
    }
    return found;
}

BOOST_AUTO_TEST_SUITE(deform_shape_test)

/**
 * A mesh with no deformer shows the geometry it holds, and nothing is copied. Two that share one
 * have one source, so what is made from it is made once.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_with_no_deformer_shows_its_own_geometry, Bench) {
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(cube->geometry());
    scene.add(other);
    const Shape first = shape(1.0F);
    const Shape second = scene.evaluate(1.0F).shape(*other);
    BOOST_CHECK(first.geometry == cube->geometry());
    BOOST_CHECK(first.source == second.source);
    BOOST_CHECK_EQUAL(first.revision, second.revision);

    // an edit moves its revision
    cube->geometry()->vertex(0)->point(glm::vec3(5.0F));
    cube->geometry()->touch();
    BOOST_CHECK(shape(1.0F).geometry == cube->geometry());
    BOOST_CHECK(shape(1.0F).revision != first.revision);

    // and an evaluation that did not see the item gives what the item holds
    BOOST_CHECK(Evaluation().shape(*cube).geometry == cube->geometry());
}

BOOST_FIXTURE_TEST_CASE(deformers_run_in_order, Bench) {
    Stack stack = offset(1, 2.0F);
    stack.add({ .id = 2, .name = "Turn", .kind = boost::make_shared<Turn>() });
    BOOST_REQUIRE(scene.deformers(cube->id(), stack));
    const glm::vec3 held = cube->geometry()->vertex(0)->point();
    const glm::vec3 by(2.0F, 0.0F, 0.0F);
    const auto at = [this](const glm::vec3& expected) {
        return glm::distance(shape(1.0F).geometry->vertex(0)->point(), expected) < 0.00001F;
    };
    BOOST_CHECK(at(Turn::by(90.0F) * (held + by)));
    BOOST_REQUIRE(stack.move(2, 0));
    BOOST_REQUIRE(scene.deformers(cube->id(), stack));
    BOOST_CHECK(at(Turn::by(90.0F) * held + by));

    // one that is off moves nothing, and with all of them off the mesh shows what it holds
    BOOST_REQUIRE(stack.enable(2, false));
    BOOST_REQUIRE(scene.deformers(cube->id(), stack));
    BOOST_CHECK(at(held + by));
    BOOST_REQUIRE(stack.enable(1, false));
    BOOST_REQUIRE(scene.deformers(cube->id(), stack));
    BOOST_CHECK(shape(1.0F).geometry == cube->geometry());
    BOOST_CHECK_EQUAL(shape(1.0F).source.item, 0U);

    // the geometry the item holds keeps its points
    BOOST_CHECK(cube->geometry()->vertex(0)->point() == held);
}

BOOST_FIXTURE_TEST_CASE(two_items_deform_one_geometry_apart, Bench) {
    const boost::shared_ptr<Mesh> other = boost::make_shared<Mesh>(cube->geometry());
    const boost::shared_ptr<Mesh> plain = boost::make_shared<Mesh>(cube->geometry());
    scene.add(other);
    scene.add(plain);
    BOOST_REQUIRE(scene.deformers(cube->id(), offset(1, 2.0F)));
    BOOST_REQUIRE(scene.deformers(other->id(), offset(2, -3.0F)));
    const Evaluation evaluation = scene.evaluate(1.0F);
    const float held = cube->geometry()->vertex(0)->point().x;
    BOOST_CHECK_EQUAL(evaluation.shape(*cube).geometry->vertex(0)->point().x, held + 2.0F);
    BOOST_CHECK_EQUAL(evaluation.shape(*other).geometry->vertex(0)->point().x, held - 3.0F);
    BOOST_CHECK(evaluation.shape(*plain).geometry == cube->geometry());
    BOOST_CHECK(evaluation.shape(*cube).source != evaluation.shape(*other).source);
    BOOST_CHECK(evaluation.shape(*cube).source != evaluation.shape(*plain).source);
}

/**
 * The attributes, creases and slots of a deformed mesh are the ones the item holds, on the same
 * parts.
 **/
BOOST_FIXTURE_TEST_CASE(what_lies_on_the_parts_stays_on_them, Bench) {
    BRep& held = *cube->geometry();
    BOOST_REQUIRE(v3d::brep::setCrease(held, v3d::brep::Domain::Edge, { 3 }, 4.0F).has_value());
    BOOST_REQUIRE(v3d::brep::addSlot(held, "Body").has_value());
    BOOST_REQUIRE(scene.deformers(cube->id(), offset(1, 2.0F)));
    const Shape found = shape(1.0F);
    BOOST_REQUIRE(found.geometry != cube->geometry());
    BOOST_CHECK(!found.geometry->attributes().layers().empty());
    BOOST_CHECK(found.geometry->attributes().layers() == held.attributes().layers());
    BOOST_CHECK(found.geometry->slots() == held.slots());
    BOOST_REQUIRE_EQUAL(found.geometry->edgeCount(), held.edgeCount());
    for (Index edge = 0; edge < held.edgeCount(); ++edge) {
        BOOST_CHECK_EQUAL(found.geometry->edge(edge)->vertex(), held.edge(edge)->vertex());
        BOOST_CHECK_EQUAL(found.geometry->edge(edge)->face(), held.edge(edge)->face());
    }
}

/**
 * Normals turn with the points: a face's, a smooth corner's, and one a file gave a corner. A face
 * none of whose points move keeps the normal it has.
 **/
BOOST_FIXTURE_TEST_CASE(normals_follow_the_points, Bench) {
    BRep& held = *cube->geometry();
    std::vector<glm::vec3> given;
    given.reserve(held.edgeCount());
    for (Index edge = 0; edge < held.edgeCount(); ++edge) {
        given.push_back(glm::normalize(held.vertex(held.edge(edge)->vertex())->point() + glm::vec3(0.0F, 0.2F, 0.1F)));
    }
    BOOST_REQUIRE(v3d::brep::setNormals(held, given).has_value());
    BOOST_REQUIRE(held.attributes().find(v3d::brep::Attributes::CUSTOM_NORMAL) != nullptr);
    Stack stack;
    stack.add({ .id = 1, .name = "Turn", .kind = boost::make_shared<Turn>(), .numbers = { { "angle", 35.0F } } });
    BOOST_REQUIRE(scene.deformers(cube->id(), stack));

    const BRep turned = *shape(1.0F).geometry;
    for (Index face = 0; face < held.faceCount(); ++face) {
        BOOST_CHECK_SMALL(glm::distance(turned.face(face)->normal(), Turn::by(35.0F) * held.face(face)->normal()), 0.0001F);
    }
    const std::vector<glm::vec3> before = v3d::brep::cornerNormals(held);
    const std::vector<glm::vec3> after = v3d::brep::cornerNormals(turned);
    BOOST_REQUIRE_EQUAL(before.size(), after.size());
    for (std::size_t corner = 0; corner < before.size(); ++corner) {
        BOOST_CHECK_SMALL(glm::distance(before[corner], given[corner]), 0.001F);
        BOOST_CHECK_SMALL(glm::distance(after[corner], Turn::by(35.0F) * before[corner]), 0.001F);
    }

    // half an offset slants the sides and leaves the bottom, whose normal here is no unit vector so
    // that making it again would show
    std::vector<Index> still;
    for (Index face = 0; face < held.faceCount(); ++face) {
        if (held.face(face)->normal().y < -0.9F) {
            still.push_back(face);
            held.face(face)->normal(glm::vec3(0.0F, -2.0F, 0.0F));
        }
    }
    held.touch();
    BOOST_REQUIRE_EQUAL(still.size(), 1U);
    Stack leaning;
    leaning.add({ .id = 2, .name = "Lean", .kind = boost::make_shared<Offset>(), .numbers = { { "half", 1.0F } } });
    BOOST_REQUIRE(scene.deformers(cube->id(), leaning));
    const BRep leant = *shape(1.0F).geometry;
    BOOST_CHECK(leant.face(still.front())->normal() == glm::vec3(0.0F, -2.0F, 0.0F));
    int slanted = 0;
    for (Index face = 0; face < held.faceCount(); ++face) {
        slanted += glm::distance(leant.face(face)->normal(), held.face(face)->normal()) > 0.1F ? 1 : 0;
    }
    BOOST_CHECK_EQUAL(slanted, 2);
}

/**
 * A keyed number follows its curve, held within its range, until an edit is pending on it. The
 * pose says the same number the shape was made with.
 **/
BOOST_FIXTURE_TEST_CASE(a_keyed_number_moves_the_points, Bench) {
    BOOST_REQUIRE(scene.deformers(cube->id(), offset(7, 2.0F)));
    const std::string path = Stack::path(7, "x");
    drive(path, 0.0F, 10.0F);
    BOOST_CHECK_SMALL(moved(1.0F).x, 0.0001F);
    BOOST_CHECK_CLOSE(moved(6.0F).x, 5.0F, 0.01F);
    const Evaluation evaluation = scene.evaluate(6.0F);
    BOOST_CHECK_CLOSE(v3d::editor::scene::values(cube->kind(), evaluation.pose(*cube), glm::vec3(0.0F)).at(path), 5.0F, 0.01F);

    // a curve that passes its keys stops at the end of the range
    v3d::animation::Curve steep;
    steep.set(1.0F, 10.0F);
    steep.set(6.0F, 40.0F);
    BOOST_REQUIRE(scene.curve(cube->id(), path, steep));
    BOOST_CHECK_CLOSE(moved(6.0F).x, 10.0F, 0.01F);

    // an edit shows until the frame is set again
    scene.frame(1);
    drive(path, 0.0F, 10.0F);
    Stack edited = cube->deformers();
    edited.set(path, 4.0F);
    cube->deformers(edited);
    BOOST_CHECK_CLOSE(scene.evaluate().shape(*cube).geometry->vertex(0)->point().x, cube->geometry()->vertex(0)->point().x + 4.0F, 0.01F);
    scene.frame(1);
    BOOST_CHECK_EQUAL(scene.evaluate().shape(*cube).geometry->vertex(0)->point().x, cube->geometry()->vertex(0)->point().x);
}

/**
 * A deformed shape has a new revision only when it is another shape, and never one it had before.
 **/
BOOST_FIXTURE_TEST_CASE(a_revision_says_when_to_look_again, Bench) {
    BOOST_REQUIRE(scene.deformers(cube->id(), offset(7, 2.0F)));
    drive(Stack::path(7, "x"), 0.0F, 10.0F);
    const Shape first = shape(1.0F);
    BOOST_CHECK_EQUAL(first.source.item, cube->id());
    BOOST_CHECK(first.source.geometry == cube->geometry());
    std::set<std::uint64_t> revisions = { first.revision };

    // before its first key and after its last a curve holds, so the frames show one shape
    BOOST_CHECK_EQUAL(shape(0.0F).revision, first.revision);
    BOOST_CHECK(shape(0.0F).geometry == first.geometry);
    const auto fresh = [&]() {
        const Shape now = shape(6.0F);
        BOOST_CHECK(now.source == first.source);
        BOOST_CHECK(revisions.insert(now.revision).second);
    };
    fresh();

    // moving the item leaves its shape
    const std::uint64_t still = shape(6.0F).revision;
    cube->translation(glm::vec3(3.0F, 0.0F, 0.0F));
    BOOST_CHECK_EQUAL(shape(6.0F).revision, still);

    // an edit of a part that no point shows is still another shape
    BOOST_REQUIRE(v3d::brep::setCrease(*cube->geometry(), v3d::brep::Domain::Edge, { 0 }, 1.0F).has_value());
    cube->geometry()->touch();
    fresh();

    // and an item taken out and put back repeats none
    scene.remove(cube->id());
    scene.add(cube);
    fresh();
}

/**
 * Moving an item computes no shape, and changing its deformers places nothing.
 **/
BOOST_FIXTURE_TEST_CASE(only_what_a_change_reaches_is_computed, Bench) {
    Evaluator evaluator;
    cube->deformers(offset(7, 2.0F));
    evaluator.add(*cube);
    evaluator.evaluate(1.0F);
    BOOST_TEST(computed(evaluator) == std::set<std::string>({ "pose", "placed", "stack", "shape" }), boost::test_tools::per_element());

    cube->translation(glm::vec3(3.0F, 0.0F, 0.0F));
    evaluator.update(*cube, {});
    evaluator.evaluate(1.0F);
    BOOST_TEST(computed(evaluator) == std::set<std::string>({ "pose", "placed" }), boost::test_tools::per_element());

    cube->deformers(offset(7, 3.0F));
    evaluator.update(*cube, {});
    evaluator.evaluate(1.0F);
    BOOST_TEST(computed(evaluator) == std::set<std::string>({ "stack", "shape" }), boost::test_tools::per_element());

    // a curve on the placement moves the item and not its points, and one on a number the reverse
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(9.0F, 4.0F);
    evaluator.curves(cube->id(), { { "translation.x", curve } });
    evaluator.evaluate(1.0F);
    evaluator.evaluate(2.0F);
    BOOST_TEST(computed(evaluator) == std::set<std::string>({ "pose", "placed" }), boost::test_tools::per_element());
    evaluator.curves(cube->id(), { { Stack::path(7, "x"), curve } });
    evaluator.evaluate(3.0F);
    evaluator.evaluate(4.0F);
    BOOST_TEST(computed(evaluator) == std::set<std::string>({ "stack", "shape" }), boost::test_tools::per_element());

    // with no deformers left there is nothing more to compute
    cube->deformers({});
    evaluator.update(*cube, {});
    BOOST_CHECK(evaluator.evaluate(5.0F).shape(*cube).geometry == cube->geometry());
    BOOST_TEST(computed(evaluator).empty());
}

/**
 * Evaluating changes nothing a document holds.
 **/
BOOST_FIXTURE_TEST_CASE(evaluating_moves_no_revision, Bench) {
    BOOST_REQUIRE(scene.deformers(cube->id(), offset(7, 2.0F)));
    drive(Stack::path(7, "x"), 0.0F, 10.0F);
    const auto before = scene.revision();
    const std::uint64_t item = cube->revision();
    const std::uint64_t changes = cube->geometry()->changes();
    const Stack stack = cube->deformers();
    moved(1.0F);
    moved(6.0F);
    BOOST_CHECK(scene.revision() == before);
    BOOST_CHECK_EQUAL(cube->revision(), item);
    BOOST_CHECK_EQUAL(cube->geometry()->changes(), changes);
    BOOST_CHECK(cube->deformers() == stack);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
