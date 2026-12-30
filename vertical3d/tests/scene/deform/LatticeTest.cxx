/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/scene/deform/Lattice.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/evaluation/Evaluator.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::Scene;
using v3d::editor::scene::deform::PerPoint;
using v3d::editor::scene::deform::pointsOf;
using v3d::editor::scene::deform::Stack;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::INTERPOLATIONS;
using v3d::editor::scene::item::lattice::Interpolation;
using v3d::editor::scene::item::lattice::Lattice;
using v3d::editor::scene::item::Mesh;

/**
 * A mesh of a unit cube whose points are pulled in, so that each is inside the box, and a lattice
 * of two points along each axis round it that the mesh bends by.
 **/
struct Bench {
    Bench() {
        for (v3d::brep::Index each = 0; each < mesh->geometry()->vertexCount(); each++) {
            v3d::brep::Vertex* const vertex = mesh->geometry()->vertex(each);
            vertex->point(vertex->point() * glm::vec3(0.5F, 0.75F, 0.25F));
        }
        mesh->geometry()->touch();
        scene.add(mesh);
        scene.add(lattice);
        lattice->cage(Cage({ 2, 2, 2 }, Interpolation::Trilinear));
        Stack stack;
        stack.add({ .id = 100, .name = "Lattice", .kind = scene.kinds().named("lattice"), .item = lattice->documentId() });
        BOOST_REQUIRE(scene.deformers(mesh->id(), stack));
    }

    PerPoint held() const {
        return pointsOf(*mesh->geometry());
    }

    PerPoint shown(float frame = 1.0F) const {
        return pointsOf(*scene.evaluate(frame).shape(*mesh).geometry);
    }

    /** Move one point of the lattice off its rest place. **/
    void pull(std::size_t point, const glm::vec3& offset) const {
        Cage cage = lattice->cage();
        cage.offset(point, offset);
        lattice->cage(cage);
    }

    boost::shared_ptr<Mesh> mesh = boost::make_shared<Mesh>(v3d::brep::cube());
    boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
    Scene scene;
};

/** How far apart the points of two shapes are, at most. **/
float apart(const PerPoint& first, const PerPoint& second) {
    BOOST_REQUIRE_EQUAL(first.size(), second.size());
    float most = 0.0F;
    for (std::size_t each = 0; each < first.size(); each++) {
        most = std::max(most, glm::length(first[each] - second[each]));
    }
    return most;
}

/**
 * The share of its offset the last point of a lattice of two along each axis has at a place, by the
 * uniform cubic B-spline whose end points stand in for those past the sides.
 **/
float splineShare(const glm::vec3& place) {
    float share = 1.0F;
    for (int axis = 0; axis < 3; axis++) {
        const float t = place[axis] + 0.5F;
        // the last point's own basis and that of the one past it
        share *= (((-3.0F * t * t * t) + (3.0F * t * t) + (3.0F * t) + 1.0F) + (t * t * t)) / 6.0F;
    }
    return share;
}

BOOST_AUTO_TEST_SUITE(deform_lattice_test)

/**
 * A lattice at rest leaves each point exactly where it was, however it and the mesh are placed.
 **/
BOOST_FIXTURE_TEST_CASE(a_lattice_at_rest_moves_nothing, Bench) {
    for (const Interpolation interpolation : INTERPOLATIONS) {
        lattice->cage(Cage({ 4, 3, 5 }, interpolation));
        lattice->placement({ .position = { 0.1F, 0.7F, 0.3F }, .rotation = glm::normalize(glm::quat(0.7F, 0.1F, 0.5F, 0.3F)), .scale = { 3.0F, 1.7F, 2.3F } });
        mesh->placement({ .position = { 0.2F, 0.1F, 0.4F }, .rotation = glm::normalize(glm::quat(0.3F, 0.9F, 0.5F, 0.3F)), .scale = { 0.7F, 1.1F, 0.9F } });
        BOOST_CHECK(shown() == held());
    }
}

/**
 * A moved corner takes each point with it by the share of the formula: the product of how far along
 * each axis the point is, or of the spline's weights there.
 **/
BOOST_FIXTURE_TEST_CASE(a_moved_corner_bends_by_the_formula, Bench) {
    const glm::vec3 offset(0.5F, 0.25F, -1.0F);
    pull(7, offset);
    PerPoint linear = held();
    PerPoint spline = held();
    for (std::size_t each = 0; each < linear.size(); each++) {
        const glm::vec3 along = held()[each] + 0.5F;
        linear[each] += offset * (along.x * along.y * along.z);
        spline[each] += offset * splineShare(held()[each]);
    }
    BOOST_CHECK_LE(apart(shown(), linear), 1e-6F);
    BOOST_CHECK_GT(apart(shown(), held()), 0.1F);
    Cage cage = lattice->cage();
    cage.interpolation(Interpolation::BSpline);
    lattice->cage(cage);
    BOOST_CHECK_LE(apart(shown(), spline), 1e-6F);
    BOOST_CHECK_GT(apart(linear, spline), 0.01F);
}

/**
 * The offset is in the lattice's space, so it is turned and scaled with the lattice into the
 * mesh's.
 **/
BOOST_FIXTURE_TEST_CASE(a_placed_lattice_bends_in_its_own_axes, Bench) {
    lattice->placement({ .position = glm::vec3(0.0F), .rotation = glm::angleAxis(1.5707963F, glm::vec3(0.0F, 0.0F, 1.0F)), .scale = glm::vec3(2.0F) });
    for (std::size_t point = 0; point < 8; point++) {
        pull(point, glm::vec3(0.1F, 0.0F, 0.0F));
    }
    PerPoint expected = held();
    for (glm::vec3& point : expected) {
        point.y += 0.2F;
    }
    BOOST_CHECK_LE(apart(shown(), expected), 1e-6F);
}

/**
 * Moving the lattice or the mesh changes how the mesh bends, and a point outside the box is left
 * alone. Moving what holds them both changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(moving_either_changes_the_bend, Bench) {
    pull(7, glm::vec3(0.5F));
    const PerPoint bent = shown();
    lattice->translation(glm::vec3(0.1F, 0.0F, 0.0F));
    const PerPoint slid = shown();
    BOOST_CHECK_GT(apart(slid, bent), 0.01F);
    lattice->translation(glm::vec3(0.0F));
    BOOST_CHECK(shown() == bent);
    mesh->translation(glm::vec3(-0.1F, 0.0F, 0.0F));
    BOOST_CHECK_LE(apart(shown(), slid), 1e-6F);

    mesh->translation(glm::vec3(0.0F));
    lattice->translation(glm::vec3(3.0F, 0.0F, 0.0F));
    BOOST_CHECK(shown() == held());
    // only the half of the mesh that is inside bends
    lattice->translation(glm::vec3(-0.5F, 0.0F, 0.0F));
    const PerPoint half = shown();
    for (std::size_t each = 0; each < half.size(); each++) {
        BOOST_CHECK_EQUAL((half[each] == held()[each]), (held()[each].x > 0.0F));
    }

    lattice->translation(glm::vec3(0.0F));
    const boost::shared_ptr<Group> group = boost::make_shared<Group>();
    scene.add(group);
    BOOST_REQUIRE(scene.parent(mesh->id(), group->id()));
    BOOST_REQUIRE(scene.parent(lattice->id(), group->id()));
    group->translation(glm::vec3(4.0F, 5.0F, 6.0F));
    BOOST_CHECK_LE(apart(shown(), bent), 1e-5F);
}

/**
 * A point the box was fitted to stays inside it. A lattice scaled to nothing bends nothing.
 **/
BOOST_FIXTURE_TEST_CASE(the_sides_are_inside_and_a_flat_lattice_is_not_run, Bench) {
    pull(7, glm::vec3(1.0F));
    lattice->placement({ .position = { 0.1F, 0.2F, 0.3F }, .rotation = glm::normalize(glm::quat(0.7F, 0.1F, 0.5F, 0.3F)), .scale = { 0.5F, 0.75F, 0.25F } });
    mesh->placement({ .position = { 0.1F, 0.2F, 0.3F }, .rotation = glm::normalize(glm::quat(0.7F, 0.1F, 0.5F, 0.3F)) });
    const PerPoint bent = shown();
    std::size_t moved = 0;
    for (std::size_t each = 0; each < bent.size(); each++) {
        moved += glm::length(bent[each] - held()[each]) > 0.1F ? 1U : 0U;
    }
    BOOST_CHECK_EQUAL(moved, 1U);
    lattice->placement({ .position = glm::vec3(0.0F), .scale = { 1.0F, 0.0F, 1.0F } });
    BOOST_CHECK(shown() == held());
}

/**
 * A deformer whose lattice is gone, or that names another kind of item or none, bends nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_missing_lattice_bends_nothing, Bench) {
    pull(7, glm::vec3(0.5F));
    const PerPoint bent = shown();
    BOOST_REQUIRE(scene.remove(lattice->id()));
    BOOST_CHECK(shown() == held());
    scene.add(lattice);
    BOOST_CHECK(shown() == bent);
    const boost::shared_ptr<Group> group = boost::make_shared<Group>();
    scene.add(group);
    for (const std::int64_t item : { std::int64_t{ 0 }, group->documentId(), mesh->documentId(), std::int64_t{ 999 } }) {
        Stack stack = mesh->deformers();
        stack.refer(100, item);
        BOOST_REQUIRE(scene.deformers(mesh->id(), stack));
        BOOST_CHECK(shown() == held());
    }
}

/**
 * Curves move a lattice's points, and the lattice itself keeps what it holds.
 **/
BOOST_FIXTURE_TEST_CASE(keyed_points_bend_with_the_frame, Bench) {
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(11.0F, 1.0F);
    BOOST_REQUIRE(scene.curve(lattice->id(), "point.7.x", curve));
    BOOST_CHECK(!scene.curve(lattice->id(), "point.8.x", curve));
    BOOST_CHECK(shown(1.0F) == held());
    const PerPoint last = shown(11.0F);
    pull(7, glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_CHECK(lattice->cage().offset(7) == glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_CHECK(shown(1.0F) == held());
    BOOST_REQUIRE(scene.curve(lattice->id(), "point.7.x", v3d::animation::Curve()));
    BOOST_CHECK(shown(1.0F) == last);
}

/**
 * An evaluation after nothing changed computes nothing, and one after the lattice's points are
 * given the numbers they had bends no mesh again.
 **/
BOOST_AUTO_TEST_CASE(an_unchanged_lattice_computes_nothing) {
    const boost::shared_ptr<Mesh> mesh = boost::make_shared<Mesh>(v3d::brep::cube());
    const boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
    mesh->documentId(1);
    lattice->documentId(2);
    Stack stack;
    stack.add({ .id = 3, .name = "Lattice", .kind = boost::make_shared<v3d::editor::scene::deform::Lattice>(), .item = 2 });
    mesh->deformers(stack);
    v3d::editor::scene::evaluation::Evaluator evaluator;
    evaluator.add(*mesh);
    evaluator.add(*lattice);
    const auto bends = [&]() {
        evaluator.update(*mesh, {});
        evaluator.update(*lattice, {});
        static_cast<void>(evaluator.evaluate(1.0F));
        std::size_t shapes = 0;
        for (const auto& name : evaluator.computed()) {
            shapes += name.item == mesh->id() && name.value == "shape" ? 1U : 0U;
        }
        return shapes;
    };
    BOOST_CHECK_EQUAL(bends(), 1U);
    BOOST_CHECK_EQUAL(bends(), 0U);
    BOOST_CHECK(evaluator.computed().empty());
    lattice->cage(Cage(lattice->cage()));
    BOOST_CHECK_EQUAL(bends(), 0U);
    Cage cage = lattice->cage();
    cage.offset(0, glm::vec3(0.5F));
    lattice->cage(cage);
    BOOST_CHECK_EQUAL(bends(), 1U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
