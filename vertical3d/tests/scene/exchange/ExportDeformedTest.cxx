/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Triangulation.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/Usd.h>
#include <api/interchange/WeightKeys.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Corners.h>
#include <vertical3d/src/scene/exchange/Deformation.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>
#include <vertical3d/tests/support/Deformers.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace scene = v3d::editor::scene;
namespace interchange = v3d::interchange;
using scene::deform::Stack;
using scene::exchange::Baking;
using scene::exchange::Deformation;
using scene::exchange::Export;
using v3d::animation::Curve;
using v3d::editor::test::Blend;
using v3d::editor::test::Bow;
using v3d::editor::test::Offset;
using v3d::editor::test::Turn;

using Points = std::vector<glm::vec3>;

constexpr float ROUNDING = 1e-5F;

// the cases' own blend shape is the only one there is
const auto BLENDS = [](const scene::deform::Kind& kind) { return kind.name() == "blend"; };

/**
 * A scene holding one cube, which plays 24 frames a second.
 **/
struct Bench {
    Bench() {
        cube->name("Cube");
        scene.add(cube);
    }

    /** Put a deformer after the cube's others, and give it one number. **/
    template <typename Kind>
    void bend(std::int64_t id, const std::string& name, const std::string& setting, float value) {
        Stack stack = cube->deformers();
        stack.add({ .id = id, .name = name, .kind = boost::make_shared<Kind>(), .numbers = { { setting, value } } });
        BOOST_REQUIRE(scene.deformers(cube->id(), stack));
    }

    /** Drive a number of the cube's by a curve through some values, each at its frame. **/
    void drive(std::int64_t id, const std::string& setting, const std::vector<std::pair<float, float>>& values,
        Curve::Interpolation interpolation = Curve::Interpolation::Bezier) {
        std::vector<Curve::Key> keys;
        keys.reserve(values.size());
        for (const auto& [frame, value] : values) {
            keys.push_back({ .frame = frame, .value = value, .interpolation = interpolation });
        }
        BOOST_REQUIRE(scene.curve(cube->id(), Stack::path(id, setting), Curve(keys)));
    }

    scene::Scene scene;
    boost::shared_ptr<scene::item::Mesh> cube = boost::make_shared<scene::item::Mesh>(v3d::brep::cube());
};

/** A node of a scene, and a time to play it at. **/
struct Moment {
    std::size_t node;
    float time;
};

/** How far off a played point and a played normal may each be. **/
struct Within {
    float point;
    float normal;
};

/** How glTF is written. **/
Baking asTargets() {
    return { .motion = Baking::Motion::Targets, .blends = BLENDS };
}

/** How USD is written. **/
Baking asPoints() {
    return { .motion = Baking::Motion::Points, .blends = BLENDS };
}

Points pointsOf(const v3d::brep::BRep& geometry) {
    Points points;
    for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
        points.push_back(geometry.vertex(vertex)->point());
    }
    return points;
}

/** The normal of each corner of a geometry, in the order an interchange mesh has them. **/
Points normalsOf(const v3d::brep::BRep& geometry) {
    const Points normals = v3d::brep::cornerNormals(geometry);
    Points found;
    for (const v3d::brep::Index corner : scene::exchange::cornersOf(geometry)) {
        found.push_back(normals[corner]);
    }
    return found;
}

/** The furthest apart two lists are at any place, or a large number when their sizes differ. **/
float apart(const Points& one, const Points& other) {
    float most = one.size() == other.size() ? 0.0F : 1e6F;
    for (std::size_t each = 0; each < std::min(one.size(), other.size()); each++) {
        most = std::max(most, glm::distance(one[each], other[each]));
    }
    return most;
}

/**
 * A node's points and normals at a time as a reader plays them, by its mesh's targets or its keyed
 * points. A time has to be a key's when the points are keyed.
 **/
std::pair<Points, Points> play(const interchange::Scene& scene, const Moment& moment) {
    const auto [node, time] = moment;
    const interchange::Mesh& mesh = scene.meshes[scene.nodes[node].mesh.value_or(0)];
    if (!mesh.pointKeys.empty()) {
        const auto key = std::ranges::find_if(mesh.pointKeys, [time](const interchange::mesh::PointKey& each) { return std::fabs(each.time - time) < ROUNDING; });
        return key == mesh.pointKeys.end() ? std::pair<Points, Points>() : std::pair(key->points, key->normals);
    }
    std::vector<float> weights = scene.nodes[node].weights;
    weights.resize(mesh.targets.size(), 0.0F);
    if (const auto keys = std::ranges::find(scene.weightKeys, node, &interchange::WeightKeys::node); keys != scene.weightKeys.end()) {
        BOOST_REQUIRE(interchange::fits(*keys, mesh.targets.size()));
        weights = interchange::sample(*keys, time);
    }
    Points points = mesh.points;
    Points normals = mesh.normals ? mesh.normals->values : Points();
    for (std::size_t target = 0; target < mesh.targets.size(); target++) {
        for (std::size_t each = 0; each < points.size(); each++) {
            points[each] += mesh.targets[target].points[each] * weights[target];
        }
        for (std::size_t each = 0; each < normals.size(); each++) {
            normals[each] += mesh.targets[target].normals[each] * weights[target];
        }
    }
    return { points, normals };
}

/**
 * Check that an exported cube plays as the editor shows it on whole frames, its points and its
 * normals each within a distance.
 **/
void checkPlayed(const Bench& bench, const Export& exported, const Within& within, std::size_t node = 0) {
    for (int frame = 0; frame <= 14; frame++) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            const boost::shared_ptr<const v3d::brep::BRep> shown = bench.scene.evaluate(static_cast<float>(frame)).shape(*bench.cube).geometry;
            // points are keyed from frame 1 to frame 11, and hold still outside them
            const float time = static_cast<float>(std::clamp(frame, 1, 11)) / 24.0F;
            const auto [points, normals] = play(exported.scene, { .node = node, .time = time });
            BOOST_CHECK_LE(apart(points, pointsOf(*shown)), within.point);
            BOOST_CHECK_LE(apart(normals, normalsOf(*shown)), within.normal);
        }
    }
}

/** How far a baked point of a bench's cube may be off. **/
float reach(const Bench& bench) {
    return Deformation(*bench.cube, bench.scene.curves(bench.cube->id()), asTargets(), 24.0F).reach();
}

std::vector<std::string> targetsOf(const interchange::Mesh& mesh) {
    std::vector<std::string> names;
    names.reserve(mesh.targets.size());
    for (const interchange::mesh::Target& target : mesh.targets) {
        names.push_back(target.name);
    }
    return names;
}

BOOST_AUTO_TEST_SUITE(export_deformed_test)

/**
 * A deformer that does not move is baked into the points and normals of a mesh of the item's own,
 * and named. An item that shows the same geometry as it is keeps it, and a deformer that is off
 * does nothing. The scene is as it was.
 **/
BOOST_AUTO_TEST_CASE(a_still_deformer_is_part_of_the_mesh) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        bench.bend<Bow>(3, "Bow", "amount", 0.4F);
        bench.bend<Offset>(4, "Aside", "x", 5.0F);
        Stack stack = bench.cube->deformers();
        BOOST_REQUIRE(stack.enable(4, false));
        BOOST_REQUIRE(bench.scene.deformers(bench.cube->id(), stack));
        const auto twin = boost::make_shared<scene::item::Mesh>(bench.cube->geometry());
        twin->name("Twin");
        bench.scene.add(twin);
        const scene::Scene::Revision before = bench.scene.revision();

        const Export exported = scene::exchange::exportScene(bench.scene, each);

        BOOST_CHECK(bench.scene.revision() == before);
        BOOST_CHECK((exported.baked == std::vector<std::string>{ "deformer Bow of mesh Cube is baked into its points" }));
        BOOST_CHECK(exported.notes.empty());
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 2U);
        BOOST_CHECK(exported.scene.meshes[0].targets.empty() && exported.scene.meshes[0].pointKeys.empty());
        BOOST_CHECK(exported.scene.weightKeys.empty());
        checkPlayed(bench, exported, { .point = 0.0F, .normal = ROUNDING });
        BOOST_CHECK_EQUAL(apart(exported.scene.meshes[1].points, pointsOf(*twin->geometry())), 0.0F);
        BOOST_CHECK_GT(apart(exported.scene.meshes[0].points, pointsOf(*twin->geometry())), 0.05F);
    }
}

/**
 * For USD, a deformer that moves is the mesh's points and normals at each frame, as the editor
 * shows them.
 **/
BOOST_AUTO_TEST_CASE(a_moving_deformer_is_points_at_each_frame) {
    Bench bench;
    bench.bend<Turn>(3, "Turn", "angle", 0.0F);
    bench.drive(3, "angle", { { 1.0F, 0.0F }, { 11.0F, 90.0F } });

    const Export exported = scene::exchange::exportScene(bench.scene, asPoints());

    BOOST_CHECK((exported.baked == std::vector<std::string>{ "deformer Turn of mesh Cube is baked into its points at each frame" }));
    BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
    BOOST_CHECK_EQUAL(exported.scene.meshes[0].pointKeys.size(), 11U);
    BOOST_CHECK(exported.scene.meshes[0].targets.empty());
    BOOST_CHECK(exported.scene.weightKeys.empty());
    checkPlayed(bench, exported, { .point = 0.0F, .normal = ROUNDING });
}

/**
 * For glTF, a deformer that moves is a few targets with weights from 0 to 1. A bend that only grows
 * is one. A bend that goes both ways is two, since no weight is below 0. A turn of a quarter, whose
 * points run along an arc, is two directions, one of them followed both ways.
 **/
BOOST_AUTO_TEST_CASE(a_moving_deformer_is_fitted_with_targets) {
    const auto check = [](const Bench& bench, std::size_t targets) {
        const Export exported = scene::exchange::exportScene(bench.scene, asTargets());
        BOOST_REQUIRE_EQUAL(exported.baked.size(), 1U);
        BOOST_CHECK(exported.baked.front().ends_with(targets == 1 ? "is baked into 1 target" : "is baked into " + std::to_string(targets) + " targets"));
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
        BOOST_CHECK(exported.scene.meshes[0].pointKeys.empty());
        BOOST_CHECK_EQUAL(exported.scene.meshes[0].targets.size(), targets);
        BOOST_REQUIRE_EQUAL(exported.scene.weightKeys.size(), 1U);
        BOOST_CHECK(std::ranges::all_of(exported.scene.weightKeys[0].values, [](float weight) { return weight >= 0.0F && weight <= 1.0F; }));
        checkPlayed(bench, exported, { .point = reach(bench), .normal = Deformation::NORMAL });
    };
    Bench grows;
    grows.bend<Bow>(3, "Bow", "amount", 0.0F);
    grows.drive(3, "amount", { { 1.0F, 0.0F }, { 11.0F, 0.2F } });
    check(grows, 1);
    Bench turns;
    turns.bend<Turn>(3, "Turn", "angle", 0.0F);
    turns.drive(3, "angle", { { 1.0F, 0.0F }, { 11.0F, 90.0F } });
    check(turns, 3);
    Bench both;
    both.bend<Offset>(3, "Offset", "x", 0.0F);
    both.drive(3, "x", { { 1.0F, 0.0F }, { 4.0F, 1.0F }, { 8.0F, -2.0F }, { 11.0F, 0.0F } });
    check(both, 2);
}

/**
 * A blend shape alone is a target under its own name, on the mesh as it is held. Its keys stay
 * where they are, and its node's weight is the one the item holds. Two items that show one geometry
 * at two weights share the mesh.
 **/
BOOST_AUTO_TEST_CASE(a_blend_shape_keeps_its_name_and_weight) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        bench.bend<Blend>(3, "Smile", "weight", 0.25F);
        bench.drive(3, "weight", { { 1.0F, 0.0F }, { 4.0F, 1.0F }, { 11.0F, 0.5F } });
        const auto twin = boost::make_shared<scene::item::Mesh>(bench.cube->geometry());
        bench.scene.add(twin);
        Stack stack;
        stack.add({ .id = 4, .name = "Smile", .kind = boost::make_shared<Blend>(), .numbers = { { "weight", 0.75F } } });
        BOOST_REQUIRE(bench.scene.deformers(twin->id(), stack));

        const Export exported = scene::exchange::exportScene(bench.scene, each);

        BOOST_CHECK(exported.baked.empty());
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
        BOOST_CHECK(targetsOf(exported.scene.meshes[0]) == std::vector<std::string>{ "Smile" });
        BOOST_CHECK_EQUAL(apart(exported.scene.meshes[0].points, pointsOf(*bench.cube->geometry())), 0.0F);
        BOOST_CHECK(exported.scene.nodes[0].weights == std::vector<float>{ 0.25F });
        BOOST_CHECK(exported.scene.nodes[1].weights == std::vector<float>{ 0.75F });
        BOOST_REQUIRE_EQUAL(exported.scene.weightKeys.size(), 1U);
        BOOST_CHECK(exported.scene.weightKeys[0].interpolation == interchange::Channel::Interpolation::CubicSpline);
        BOOST_CHECK((exported.scene.weightKeys[0].values == std::vector<float>{ 0.0F, 1.0F, 0.5F }));
        checkPlayed(bench, exported, { .point = ROUNDING, .normal = ROUNDING });
    }
}

/**
 * A blend shape's weights are sampled on each frame when keys cannot hold them: two whose keys are
 * on different frames, and a curve that leaves the weight's range between its keys.
 **/
BOOST_AUTO_TEST_CASE(weights_no_keys_hold_are_sampled) {
    Bench bench;
    bench.bend<Blend>(3, "Smile", "weight", 0.0F);
    bench.bend<Blend>(4, "Frown", "weight", 0.0F);
    bench.drive(3, "weight", { { 1.0F, 0.0F }, { 11.0F, 1.0F } });
    bench.drive(4, "weight", { { 3.0F, 0.0F }, { 8.0F, 1.0F } });
    const Export apart = scene::exchange::exportScene(bench.scene, asTargets());
    BOOST_REQUIRE_EQUAL(apart.scene.weightKeys.size(), 1U);
    BOOST_CHECK_EQUAL(apart.scene.weightKeys[0].times.size(), 11U);
    BOOST_CHECK((targetsOf(apart.scene.meshes[0]) == std::vector<std::string>{ "Smile", "Frown" }));
    checkPlayed(bench, apart, { .point = ROUNDING, .normal = 0.01F });

    Bench past;
    past.bend<Blend>(3, "Smile", "weight", 0.0F);
    BOOST_REQUIRE(past.scene.curve(past.cube->id(), Stack::path(3, "weight"),
        Curve({ { .frame = 1.0F, .value = 1.0F, .in = 1.0F, .out = 1.0F, .automatic = false },
            { .frame = 11.0F, .value = 1.0F, .in = -1.0F, .out = -1.0F, .automatic = false } })));
    const Export held = scene::exchange::exportScene(past.scene, asTargets());
    BOOST_REQUIRE_EQUAL(held.scene.weightKeys.size(), 1U);
    BOOST_CHECK(held.scene.weightKeys[0].values == std::vector<float>(11, 1.0F));
}

/**
 * A blend shape beneath a bend that does not move is carried through it, with its own name and
 * weight, while every point stays within reach. A deeper bend takes it further, and it is baked.
 **/
BOOST_AUTO_TEST_CASE(a_blend_shape_beneath_a_still_bend_is_kept_within_reach) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        for (const bool deep : { false, true }) {
            Bench bench;
            bench.bend<Blend>(3, "Smile", "weight", 0.0F);
            bench.bend<Bow>(4, "Bow", "amount", deep ? 1.0F : 0.01F);
            bench.drive(3, "weight", { { 1.0F, 0.0F }, { 11.0F, 1.0F } });

            const Export exported = scene::exchange::exportScene(bench.scene, each);

            BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
            const interchange::Mesh& mesh = exported.scene.meshes[0];
            BOOST_CHECK_EQUAL(exported.baked.size(), deep ? 2U : 1U);
            BOOST_CHECK_EQUAL(std::ranges::contains(targetsOf(mesh), "Smile"), !deep);
            BOOST_CHECK_EQUAL(mesh.pointKeys.empty(), !deep || each.motion == Baking::Motion::Targets);
            checkPlayed(bench, exported, { .point = reach(bench), .normal = Deformation::NORMAL });
        }
    }
}

/**
 * A blend shape beneath a bend that moves is baked with it. In glTF one after it is kept beside the
 * fitted targets, and in USD none is.
 **/
BOOST_AUTO_TEST_CASE(a_moving_bend_takes_the_blend_shapes_beneath_it) {
    Bench bench;
    bench.bend<Blend>(3, "Smile", "weight", 0.0F);
    bench.bend<Turn>(4, "Turn", "angle", 0.0F);
    bench.bend<Blend>(5, "Frown", "weight", 0.0F);
    bench.drive(3, "weight", { { 1.0F, 0.0F }, { 11.0F, 1.0F } });
    bench.drive(4, "angle", { { 1.0F, 0.0F }, { 11.0F, 40.0F } });
    bench.drive(5, "weight", { { 1.0F, 0.2F }, { 6.0F, 1.0F } });

    const Export gltf = scene::exchange::exportScene(bench.scene, asTargets());
    BOOST_REQUIRE_EQUAL(gltf.scene.meshes.size(), 1U);
    BOOST_CHECK_EQUAL(gltf.baked.size(), 2U);
    BOOST_CHECK_EQUAL(targetsOf(gltf.scene.meshes[0]).front(), "Frown");
    BOOST_CHECK(!std::ranges::contains(targetsOf(gltf.scene.meshes[0]), "Smile"));
    BOOST_CHECK_GT(gltf.scene.meshes[0].targets.size(), 1U);
    checkPlayed(bench, gltf, { .point = reach(bench), .normal = 0.05F });

    const Export usd = scene::exchange::exportScene(bench.scene, asPoints());
    BOOST_CHECK_EQUAL(usd.baked.size(), 3U);
    BOOST_CHECK(usd.scene.meshes[0].targets.empty() && usd.scene.weightKeys.empty());
    checkPlayed(bench, usd, { .point = 0.0F, .normal = ROUNDING });
}

/**
 * A deformer that reads other items is left out with a note, and the others are baked without it.
 **/
BOOST_AUTO_TEST_CASE(a_skin_is_left_out_with_a_note) {
    for (const Baking& each : { asTargets(), asPoints() }) {
        Bench bench;
        BOOST_REQUIRE(v3d::brep::weight::addGroup(*bench.cube->geometry(), "Bone").has_value());
        BOOST_REQUIRE(v3d::brep::weight::set(*bench.cube->geometry(), { 0 }, 0, 1.0F, {}).has_value());
        bench.cube->geometry()->touch();
        const auto joint = boost::make_shared<scene::item::Joint>();
        bench.scene.add(joint);
        bench.bend<Offset>(3, "Aside", "x", 5.0F);
        Stack stack = bench.cube->deformers();
        stack.add({ .id = 4, .name = "Skin", .kind = bench.scene.kinds().named("skin"),
            .skinning = { .binds = { { .group = "Bone", .joint = joint->documentId() } } } });
        BOOST_REQUIRE(bench.scene.deformers(bench.cube->id(), stack));
        joint->translation(glm::vec3(0.0F, 9.0F, 0.0F));
        BOOST_CHECK_CLOSE(pointsOf(*bench.scene.evaluate(1.0F).shape(*bench.cube).geometry).front().y, pointsOf(*bench.cube->geometry()).front().y + 9.0F, 0.001F);

        const Export exported = scene::exchange::exportScene(bench.scene, each);
        BOOST_CHECK((exported.baked == std::vector<std::string>{ "deformer Aside of mesh Cube is baked into its points", "deformer Skin of mesh Cube is left out" }));
        BOOST_REQUIRE_EQUAL(exported.scene.meshes.size(), 1U);
        const glm::vec3 first = exported.scene.meshes[0].points.front();
        BOOST_CHECK_SMALL(glm::distance(first, pointsOf(*bench.cube->geometry()).front() + glm::vec3(5.0F, 0.0F, 0.0F)), 1e-5F);
    }
}

/**
 * What was made of a moving mesh goes into each file and comes out of it. A scene in centimetres
 * has its targets and its keyed points in metres.
 **/
BOOST_AUTO_TEST_CASE(a_baked_mesh_reads_back_from_its_file) {
    Bench bench;
    bench.scene.length(scene::Length::Centimetre);
    bench.bend<Turn>(3, "Turn", "angle", 0.0F);
    bench.bend<Blend>(4, "Smile", "weight", 0.5F);
    bench.drive(3, "angle", { { 1.0F, 0.0F }, { 11.0F, 90.0F } });
    boost::filesystem::create_directories("written");

    const auto check = [&bench](const interchange::Read& read) {
        BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
        BOOST_REQUIRE_EQUAL(read->scene.nodes.size(), 1U);
        // a reader may split a point the file holds twice, so the box round the points is compared
        for (int frame = 1; frame <= 11; frame++) {
            const auto [points, normals] = play(read->scene, { .node = 0, .time = static_cast<float>(frame) / 24.0F });
            BOOST_REQUIRE(!points.empty());
            const Points shown = pointsOf(*bench.scene.evaluate(static_cast<float>(frame)).shape(*bench.cube).geometry);
            for (int axis = 0; axis < 3; axis++) {
                const auto along = [axis](const glm::vec3& point) { return point[axis]; };
                BOOST_CHECK_SMALL((std::ranges::max(points, {}, along)[axis] * 100.0F) - std::ranges::max(shown, {}, along)[axis], reach(bench) * 1.1F);
                BOOST_CHECK_SMALL((std::ranges::min(points, {}, along)[axis] * 100.0F) - std::ranges::min(shown, {}, along)[axis], reach(bench) * 1.1F);
            }
        }
    };
    const auto gltf = interchange::gltf::write(scene::exchange::exportScene(bench.scene, asTargets()).scene, "written/deformed.glb");
    BOOST_REQUIRE_MESSAGE(gltf, (gltf ? std::string() : gltf.error().describe()));
    BOOST_CHECK(gltf->empty());
    const interchange::Read fromGltf = interchange::gltf::read("written/deformed.glb", {});
    check(fromGltf);
    BOOST_CHECK_EQUAL(targetsOf(fromGltf->scene.meshes.at(0)).front(), "Smile");

    const auto usd = interchange::usd::write(scene::exchange::exportScene(bench.scene, asPoints()).scene, "written/deformed.usda", 0.01);
    BOOST_REQUIRE_MESSAGE(usd, (usd ? std::string() : usd.error().describe()));
    BOOST_CHECK(usd->empty());
    check(interchange::usd::read("written/deformed.usda", {}));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
