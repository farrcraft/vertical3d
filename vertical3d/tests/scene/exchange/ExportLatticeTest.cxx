/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Primitives.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/Mesh.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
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
using scene::item::lattice::Cage;
using scene::item::lattice::Lattice;

/**
 * A cube that bends by a lattice round it, one corner of which is pulled out.
 **/
struct Bench {
    Bench() {
        cube->name("Cube");
        lattice->name("Lattice");
        Cage cage({ 2, 2, 2 });
        cage.offset(7, glm::vec3(1.0F, 0.0F, 0.0F));
        lattice->cage(cage);
        scene.add(cube);
        scene.add(lattice);
        Stack stack;
        stack.add({ .id = 100, .name = "Lattice", .kind = scene.kinds().named("lattice"), .item = lattice->documentId() });
        BOOST_REQUIRE(scene.deformers(cube->id(), stack));
    }

    void drive(const scene::item::Item& item, const std::string& path, float first, float last) {
        v3d::animation::Curve curve;
        curve.set(1.0F, first);
        curve.set(5.0F, last);
        BOOST_REQUIRE(scene.curve(item.id(), path, curve));
    }

    scene::Scene scene;
    boost::shared_ptr<scene::item::Mesh> cube = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
    boost::shared_ptr<Lattice> lattice = boost::make_shared<Lattice>();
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

/** Check that an exported cube has the editor's points keyed on each frame from 1 to 5. **/
void checkKeyed(const Bench& bench) {
    const Export exported = scene::exchange::exportScene(bench.scene, { .motion = Baking::Motion::Points });
    BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
    BOOST_REQUIRE_EQUAL(exported.scene.meshes[0].pointKeys.size(), 5U);
    for (std::size_t key = 0; key < 5; key++) {
        const PerPoint shown = scene::deform::pointsOf(*bench.scene.evaluate(static_cast<float>(key + 1)).shape(*bench.cube).geometry);
        BOOST_CHECK_LE(apart(exported.scene.meshes[0].pointKeys[key].points, shown), 1e-5F);
    }
}

BOOST_AUTO_TEST_SUITE(export_lattice_test)

/**
 * A still lattice is baked into the points once, and the lattice is a node with no mesh, which a
 * note says.
 **/
BOOST_FIXTURE_TEST_CASE(a_still_lattice_is_baked_once, Bench) {
    for (const Baking::Motion motion : { Baking::Motion::Points, Baking::Motion::Targets }) {
        const Export exported = scene::exchange::exportScene(scene, { .motion = motion });
        BOOST_REQUIRE_EQUAL(exported.scene.nodes.size(), 2U);
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
        BOOST_CHECK(exported.scene.meshes[0].pointKeys.empty());
        BOOST_CHECK(exported.scene.meshes[0].targets.empty());
        BOOST_CHECK_LE(apart(exported.scene.meshes[0].points, scene::deform::pointsOf(*scene.evaluate().shape(*cube).geometry)), 1e-6F);
        BOOST_CHECK_GT(apart(exported.scene.meshes[0].points, scene::deform::pointsOf(*cube->geometry())), 0.1F);
        BOOST_CHECK((exported.notes == std::vector<std::string>{ "lattice Lattice is written as a group, since the file holds no lattice" }));
    }
}

/**
 * Keys on a point of the lattice, or on where the lattice or the mesh is, bake every frame.
 **/
BOOST_AUTO_TEST_CASE(a_keyed_lattice_is_baked_on_each_frame) {
    Bench point;
    point.drive(*point.lattice, "point.7.x", 0.0F, 1.0F);
    checkKeyed(point);
    Bench slid;
    slid.drive(*slid.lattice, "translation.x", 0.0F, 1.0F);
    checkKeyed(slid);
    Bench mesh;
    mesh.drive(*mesh.cube, "translation.x", 0.0F, 1.0F);
    checkKeyed(mesh);
}

/**
 * Keys on a group that holds both leave the points still, so they are baked once.
 **/
BOOST_FIXTURE_TEST_CASE(what_moves_both_bakes_no_frames, Bench) {
    const boost::shared_ptr<scene::item::Group> group = boost::make_shared<scene::item::Group>();
    scene.add(group);
    BOOST_REQUIRE(scene.parent(cube->id(), group->id()));
    BOOST_REQUIRE(scene.parent(lattice->id(), group->id()));
    drive(*group, "translation.x", 0.0F, 1.0F);
    const Export exported = scene::exchange::exportScene(scene, { .motion = Baking::Motion::Points });
    BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
    BOOST_CHECK(exported.scene.meshes[0].pointKeys.empty());
}

/**
 * A deformer whose lattice is gone leaves the mesh as it holds it.
 **/
BOOST_FIXTURE_TEST_CASE(a_missing_lattice_bakes_nothing, Bench) {
    BOOST_REQUIRE(scene.remove(lattice->id()));
    const Export exported = scene::exchange::exportScene(scene, { .motion = Baking::Motion::Targets });
    BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
    BOOST_CHECK(exported.scene.meshes[0].points == scene::deform::pointsOf(*cube->geometry()));
    BOOST_CHECK(exported.notes.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
