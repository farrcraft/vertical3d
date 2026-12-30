/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Operations.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Deformers.h>

#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
using v3d::brep::BRep;
using v3d::brep::Index;
using v3d::editor::scene::item::Mesh;
using v3d::editor::scene::Scene;
using Names = std::vector<std::string>;

/**
 * A flat mesh with two targets: up, which raises its first two points by one, and out, which moves
 * its first point by two along x. Blend shapes 1 and 2 add them.
 **/
struct Bench {
    Bench() {
        up[0] = up[1] = glm::vec3(0.0F, 0.0F, 1.0F);
        out[0] = glm::vec3(2.0F, 0.0F, 0.0F);
        BRep* const geometry = sheet->geometry().get();
        BOOST_REQUIRE(deform::addTarget(geometry, "up", up).has_value());
        BOOST_REQUIRE(deform::addTarget(geometry, "out", out).has_value());
        geometry->touch();
        scene.add(sheet);
    }

    /** Give the mesh both blend shapes with some weights. **/
    void blend(float first, float second) {
        deform::Stack stack;
        stack.add({ .id = 1, .name = "Up", .kind = scene.kinds().named("blendshape"), .numbers = { { "weight", first } }, .target = "up" });
        stack.add({ .id = 2, .name = "Out", .kind = scene.kinds().named("blendshape"), .numbers = { { "weight", second } }, .target = "out" });
        BOOST_REQUIRE(scene.deformers(sheet->id(), stack));
    }

    /** How far the shape has moved each point at a frame. **/
    deform::PerPoint moved(float frame = 1.0F) const {
        deform::PerPoint made = deform::pointsOf(*scene.evaluate(frame).shape(*sheet).geometry);
        for (Index point = 0; point < made.size(); point++) {
            made[point] -= sheet->geometry()->vertex(point)->point();
        }
        return made;
    }

    Scene scene;
    boost::shared_ptr<Mesh> sheet = boost::make_shared<Mesh>(v3d::brep::plane());
    deform::PerPoint up = deform::PerPoint(4, glm::vec3(0.0F));
    deform::PerPoint out = deform::PerPoint(4, glm::vec3(0.0F));
};

BOOST_AUTO_TEST_SUITE(blend_test)

/**
 * Two blend shapes add their targets, each by its weight, and a weight below nothing turns one
 * round. A point in neither stays where it is.
 **/
BOOST_FIXTURE_TEST_CASE(weights_add_test, Bench) {
    blend(0.5F, 0.25F);
    BOOST_CHECK(moved() == (deform::PerPoint{ glm::vec3(0.5F, 0.0F, 0.5F), glm::vec3(0.0F, 0.0F, 0.5F), glm::vec3(0.0F), glm::vec3(0.0F) }));
    blend(-1.0F, 2.0F);
    BOOST_CHECK(moved() == (deform::PerPoint{ glm::vec3(4.0F, 0.0F, -1.0F), glm::vec3(0.0F, 0.0F, -1.0F), glm::vec3(0.0F), glm::vec3(0.0F) }));
    blend(0.0F, 0.0F);
    BOOST_CHECK(moved() == deform::PerPoint(4, glm::vec3(0.0F)));
}

/**
 * A keyed weight follows its curve.
 **/
BOOST_FIXTURE_TEST_CASE(a_weight_is_keyed_test, Bench) {
    blend(0.0F, 0.0F);
    v3d::animation::Curve curve;
    curve.set(1.0F, 0.0F);
    curve.set(5.0F, 1.0F);
    scene.curve(sheet->id(), "deformer.1.weight", curve);
    BOOST_CHECK(moved(1.0F)[0] == glm::vec3(0.0F));
    BOOST_CHECK_SMALL(moved(3.0F)[0].z - 0.5F, 0.0001F);
    BOOST_CHECK(moved(5.0F)[0] == glm::vec3(0.0F, 0.0F, 1.0F));
}

/**
 * A blend shape moves a point from where the deformers before it left it, by an offset that they do
 * not change. One that is off, or whose target the geometry does not have, moves nothing.
 **/
BOOST_FIXTURE_TEST_CASE(an_offset_is_added_in_order_test, Bench) {
    const auto blendshape = scene.kinds().named("blendshape");
    const deform::Deformer raising{ .id = 1, .name = "Up", .kind = blendshape, .numbers = { { "weight", 1.0F } }, .target = "up" };
    deform::Stack stack = v3d::editor::test::offset(3, 1.0F);
    stack.add(raising);
    BOOST_REQUIRE(scene.deformers(sheet->id(), stack));
    BOOST_CHECK(moved()[0] == glm::vec3(1.0F, 0.0F, 1.0F));
    BOOST_REQUIRE(stack.enable(1, false));
    BOOST_REQUIRE(scene.deformers(sheet->id(), stack));
    BOOST_CHECK(moved()[0] == glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_REQUIRE(stack.enable(1, true) && stack.aim(1, "gone"));
    BOOST_CHECK(!stack.aim(9, "gone"));
    BOOST_REQUIRE(scene.deformers(sheet->id(), stack));
    BOOST_CHECK(moved()[0] == glm::vec3(1.0F, 0.0F, 0.0F));
}

/**
 * The shape a blend shape makes has no targets and no held shape. The geometry keeps them.
 **/
BOOST_FIXTURE_TEST_CASE(a_shape_holds_no_targets_test, Bench) {
    BOOST_REQUIRE(deform::holdShape(sheet->geometry().get()).has_value());
    blend(1.0F, 0.0F);
    const auto shape = scene.evaluate().shape(*sheet).geometry;
    BOOST_CHECK(deform::targetsOf(shape->attributes()).empty());
    BOOST_CHECK(deform::heldShape(shape->attributes()) == nullptr);
    BOOST_CHECK(deform::targetsOf(sheet->geometry()->attributes()) == (Names{ "up", "out" }));
    BOOST_CHECK(deform::heldShape(sheet->geometry()->attributes()) != nullptr);
}

/**
 * A target has a name of its own and one offset for each point. Renaming one keeps its place.
 **/
BOOST_FIXTURE_TEST_CASE(targets_are_named_test, Bench) {
    BRep* const geometry = sheet->geometry().get();
    BOOST_CHECK(!deform::addTarget(geometry, "up", up).has_value());
    BOOST_CHECK(!deform::addTarget(geometry, "", up).has_value());
    BOOST_CHECK(!deform::addTarget(geometry, "short", deform::PerPoint(3)).has_value());
    BOOST_CHECK(deform::renameTarget(&geometry->attributes(), "up", "rise"));
    BOOST_CHECK(!deform::renameTarget(&geometry->attributes(), "up", "rise"));
    BOOST_CHECK(deform::targetsOf(geometry->attributes()) == (Names{ "rise", "out" }));
    BOOST_REQUIRE(deform::targetNamed(geometry->attributes(), "rise") != nullptr);
    BOOST_CHECK(*deform::targetNamed(geometry->attributes(), "rise") == up);
    BOOST_CHECK(deform::removeTarget(&geometry->attributes(), "rise"));
    BOOST_CHECK(!deform::removeTarget(&geometry->attributes(), "rise"));
    BOOST_CHECK(!deform::releaseShape(&geometry->attributes()));
    BOOST_CHECK(deform::targetsOf(geometry->attributes()) == Names{ "out" });
}

/**
 * An operation that adds a point gives it an offset made from those of the points it is made from,
 * so the blended shape keeps its form.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_point_is_carried_test, Bench) {
    BRep& geometry = *sheet->geometry();
    Index edge = 0;
    while (geometry.edge(edge)->vertex() != 0) {
        edge++;
    }
    Index before = geometry.edge(edge)->next();
    while (geometry.edge(before)->next() != edge) {
        before = geometry.edge(before)->next();
    }
    const Index from = geometry.edge(before)->vertex();
    const auto made = v3d::brep::splitEdge(geometry, edge);
    BOOST_REQUIRE(made.has_value());
    const deform::PerPoint& offsets = *deform::targetNamed(geometry.attributes(), "out");
    BOOST_REQUIRE_EQUAL(offsets.size(), geometry.vertexCount());
    BOOST_CHECK(offsets[*made] == (out[0] + out[from]) * 0.5F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
