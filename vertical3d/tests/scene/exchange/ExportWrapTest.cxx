/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/Mesh.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/deform/wrap/Binding.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace scene = v3d::editor::scene;
using scene::deform::PerPoint;
using scene::deform::Stack;
using scene::exchange::Baking;
using scene::exchange::Export;

/**
 * A plane bound to a cube that it cuts through, and a lattice that the cube bends by. The plane is
 * the first mesh of an export.
 **/
struct Bench {
    Bench() {
        plane->name("Plane");
        cube->name("Cube");
        lattice->name("Lattice");
        scene->add(plane);
        scene->add(cube);
        scene->add(lattice);
        Stack stack;
        stack.add({ .id = 100, .name = "Lattice", .kind = scene->kinds().named("lattice"), .item = lattice->documentId() });
        BOOST_REQUIRE(scene->deformers(cube->id(), stack));
        scene->nextDocumentId(200);
        const v3d::editor::command::Deform::Made made = v3d::editor::command::Deform::bind({ .scene = scene, .mesh = plane }, cube);
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    void drive(const scene::item::Item& item, const std::string& path) const {
        v3d::animation::Curve curve;
        curve.set(1.0F, 0.0F);
        curve.set(5.0F, 1.0F);
        BOOST_REQUIRE(scene->curve(item.id(), path, curve));
    }

    /** The plane as an export writes it. **/
    v3d::interchange::Mesh exported() const {
        const Export made = scene::exchange::exportScene(*scene, { .motion = Baking::Motion::Points });
        BOOST_REQUIRE_EQUAL(made.scene.meshes.size(), 2U);
        BOOST_REQUIRE_EQUAL(made.scene.meshes[0].points.size(), plane->geometry()->vertexCount());
        return made.scene.meshes[0];
    }

    PerPoint shown(float frame) const {
        return scene::deform::pointsOf(*scene->evaluate(frame).shape(*plane).geometry);
    }

    boost::shared_ptr<scene::Scene> scene = boost::make_shared<scene::Scene>();
    boost::shared_ptr<scene::item::Mesh> plane = boost::make_shared<scene::item::Mesh>(v3d::brep::plane());
    boost::shared_ptr<scene::item::Mesh> cube = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    boost::shared_ptr<scene::item::lattice::Lattice> lattice = boost::make_shared<scene::item::lattice::Lattice>();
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

/** Check that the plane is written as the editor shows it on each frame from 1 to 5. **/
void checkKeyed(const Bench& bench) {
    const v3d::interchange::Mesh made = bench.exported();
    BOOST_REQUIRE_EQUAL(made.pointKeys.size(), 5U);
    for (std::size_t key = 0; key < 5; key++) {
        BOOST_CHECK_LE(apart(made.pointKeys[key].points, bench.shown(static_cast<float>(key + 1))), 1e-5F);
    }
    BOOST_CHECK_GT(apart(made.pointKeys[4].points, made.pointKeys[0].points), 0.01F);
}

BOOST_AUTO_TEST_SUITE(export_wrap_test)

/**
 * A still wrap is baked into the points once.
 **/
BOOST_FIXTURE_TEST_CASE(a_still_wrap_is_baked_once, Bench) {
    cube->translation(glm::vec3(0.0F, 0.5F, 0.0F));
    const v3d::interchange::Mesh made = exported();
    BOOST_CHECK(made.pointKeys.empty());
    BOOST_CHECK_LE(apart(made.points, shown(1.0F)), 1e-6F);
    BOOST_CHECK_GT(apart(made.points, scene::deform::pointsOf(*plane->geometry())), 0.4F);
}

/**
 * Keys on the surface, on the mesh, or on a lattice that bends the surface bake every frame.
 **/
BOOST_AUTO_TEST_CASE(a_keyed_surface_is_baked_on_each_frame) {
    const Bench surface;
    surface.drive(*surface.cube, "translation.x");
    checkKeyed(surface);
    const Bench mesh;
    mesh.drive(*mesh.plane, "translation.x");
    checkKeyed(mesh);
    const Bench bent;
    for (const int point : { 0, 2, 6, 8, 18, 20, 24, 26 }) {
        bent.drive(*bent.lattice, "point." + std::to_string(point) + ".x");
    }
    checkKeyed(bent);
}

/**
 * Keys on a group that holds both leave the points still, so they are baked once.
 **/
BOOST_FIXTURE_TEST_CASE(what_moves_both_bakes_no_frames, Bench) {
    const boost::shared_ptr<scene::item::Group> group = boost::make_shared<scene::item::Group>();
    scene->add(group);
    BOOST_REQUIRE(scene->parent(plane->id(), group->id()));
    BOOST_REQUIRE(scene->parent(cube->id(), group->id()));
    BOOST_REQUIRE(scene->parent(lattice->id(), group->id()));
    drive(*group, "translation.x");
    BOOST_CHECK(exported().pointKeys.empty());
}

/**
 * A wrap that does not fit leaves the mesh as it holds it, and a note says why. One that is off
 * gives no note.
 **/
BOOST_FIXTURE_TEST_CASE(a_wrap_that_does_not_fit_is_noted, Bench) {
    drive(*cube, "translation.x");
    Stack stack = plane->deformers();
    scene::deform::wrap::Binding other = *stack.deformers().front().binding;
    other.surface += 1;
    BOOST_REQUIRE(stack.bind(stack.deformers().front().id, boost::make_shared<scene::deform::wrap::Binding>(other)));
    BOOST_REQUIRE(scene->deformers(plane->id(), stack));
    const std::string note =
        "wrap Wrap of mesh Plane is left out, since the vertices or faces of the mesh it follows are not those it was bound to";
    const auto noted = [&]() { return std::ranges::count(scene::exchange::exportScene(*scene, { .motion = Baking::Motion::Points }).notes, note); };
    BOOST_CHECK_EQUAL(noted(), 1);
    BOOST_CHECK(exported().pointKeys.empty());
    BOOST_CHECK(exported().points == scene::deform::pointsOf(*plane->geometry()));
    BOOST_REQUIRE(stack.enable(stack.deformers().front().id, false));
    BOOST_REQUIRE(scene->deformers(plane->id(), stack));
    BOOST_CHECK_EQUAL(noted(), 0);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
