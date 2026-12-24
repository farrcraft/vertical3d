/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Channel.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/interchange/usd/Usd.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Validate.h"

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Mesh;
using v3d::interchange::Scene;
using v3d::interchange::mesh::Domain;
using v3d::interchange::mesh::PointKey;
using v3d::interchange::test::blended;
using v3d::interchange::test::checkNear;
using v3d::interchange::test::checkWeights;
using v3d::interchange::test::deforming;
using v3d::interchange::test::following;
using v3d::interchange::test::frameTimes;
using v3d::interchange::test::holding;
using v3d::interchange::test::keyed;
using v3d::interchange::test::keysOf;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::pointsAt;
using v3d::interchange::test::weightsAt;
using v3d::material::test::required;

Imported readFile(const std::string& path) {
    const v3d::interchange::Read read = v3d::interchange::usd::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

std::vector<std::string> writeFile(const Scene& scene, const std::string& path, double metresPerUnit = 1.0) {
    boost::filesystem::create_directories("written");
    const auto written = v3d::interchange::usd::write(scene, path, metresPerUnit);
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    v3d::interchange::usd::test::validate(path);
    return *written;
}

std::size_t notesWith(const std::vector<std::string>& notes, const std::string& text) {
    return static_cast<std::size_t>(std::ranges::count_if(notes, [&text](const std::string& note) { return note.contains(text); }));
}

const Mesh& meshOf(const Scene& scene, const std::string& node) {
    return scene.meshes[*scene.nodes[nodeCalled(scene, node)].mesh];
}

void checkSame(const std::vector<glm::vec3>& actual, const std::vector<glm::vec3>& expected) {
    BOOST_REQUIRE_EQUAL(actual.size(), expected.size());
    for (std::size_t index = 0; index < expected.size(); index++) {
        checkNear(actual[index], expected[index]);
    }
}

BOOST_AUTO_TEST_SUITE(usd_shape_test)

/**
 * Blender's shape keys are read as targets, with their names, offsets and keyed weights, and the
 * mesh its lattice bends as points and normals at each frame. The skeleton Blender adds for the
 * shape keys is no node, and what binds the mesh to it no attribute.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_what_blender_deforms_test) {
    const Imported read = readFile("data/shapes.usda");
    const Scene& scene = read.scene;

    BOOST_CHECK_EQUAL(scene.nodes.size(), 2U);
    const std::size_t face = nodeCalled(scene, "Face");
    const Mesh& mesh = meshOf(scene, "Face");
    BOOST_CHECK(mesh.others.empty());
    BOOST_REQUIRE_EQUAL(mesh.targets.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.targets[0].name, "Smile");
    BOOST_CHECK_EQUAL(mesh.targets[1].name, "Frown");
    const glm::vec3 none(0.0F);
    checkSame(mesh.targets[0].points, { glm::vec3(0.0F, 0.0F, 0.5F), none, none, none });
    checkSame(mesh.targets[1].points, { none, none, none, glm::vec3(0.0F, 0.0F, -0.25F) });
    BOOST_CHECK(scene.nodes[face].weights == std::vector<float>({ 0.0F, 0.5F }));
    BOOST_REQUIRE_EQUAL(scene.weightKeys.size(), 1U);
    BOOST_CHECK_CLOSE(weightsAt(scene, "Face", 2.0F / 24.0F)[0], 0.25F, 0.01F);
    BOOST_CHECK_CLOSE(weightsAt(scene, "Face", 1.0F)[0], 1.0F, 0.01F);
    BOOST_CHECK_CLOSE(weightsAt(scene, "Face", 1.0F)[1], 0.5F, 0.01F);

    const Mesh& flag = meshOf(scene, "Flag");
    BOOST_CHECK(flag.targets.empty());
    BOOST_REQUIRE_EQUAL(flag.pointKeys.size(), 5U);
    for (std::size_t frame = 0; frame < 5; frame++) {
        const PointKey& key = flag.pointKeys[frame];
        const float height = static_cast<float>(frame) / 4.0F;
        BOOST_CHECK_CLOSE(key.time, static_cast<float>(frame + 1) / 24.0F, 0.01F);
        checkSame(key.points, { { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { -1.0F, 1.0F, height }, { 1.0F, 1.0F, height } });
        checkSame(key.normals, std::vector<glm::vec3>(4, glm::normalize(glm::vec3(0.0F, -height / 2.0F, 1.0F))));
    }
    BOOST_CHECK_EQUAL(notesWith(read.notes, "mesh FaceMesh has morph targets, and its points are read at rest"), 1U);
    BOOST_CHECK_EQUAL(notesWith(read.notes, "node Face has keyed morph weights, and its mesh is read at rest"), 1U);
    BOOST_CHECK_EQUAL(notesWith(read.notes, "mesh FlagMesh has keyed points, and is read at rest"), 1U);
}

/**
 * Targets, weights and keyed points come back as they were written, in each form of stage and in
 * another unit. The nodes are those written, with no skeleton among them.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_shapes_back_as_they_were_test) {
    Scene scene = deforming();
    scene.meshes.push_back(keyed("FlagMesh"));
    scene.nodes.push_back(holding("Flag", 3, {}, 12.0F));
    for (const auto& [path, unit] : { std::pair("written/shapes.usda", 1.0), std::pair("written/shapes.usdc", 0.01), std::pair("written/shapes.usdz", 1.0) }) {
        BOOST_TEST_CONTEXT(path) {
            BOOST_CHECK(writeFile(scene, path, unit).empty());

            const Scene read = readFile(path).scene;

            BOOST_REQUIRE_EQUAL(read.nodes.size(), scene.nodes.size());
            BOOST_CHECK(read.nodes[nodeCalled(read, "Beneath")].parent == nodeCalled(read, "Head"));
            BOOST_CHECK(read.nodes[nodeCalled(read, "First")].mesh == read.nodes[nodeCalled(read, "Second")].mesh);
            checkNear(read.nodes[nodeCalled(read, "Face")].placement.position, scene.nodes[0].placement.position);
            checkWeights(read, scene, frameTimes());
            for (const std::string name : { "Face", "Head", "Second" }) {
                BOOST_TEST_CONTEXT(name) {
                    const Mesh& after = meshOf(read, name);
                    const Mesh& before = meshOf(scene, name);
                    BOOST_CHECK(after.others.empty());
                    checkSame(after.points, before.points);
                    for (std::size_t target = 0; target < 2; target++) {
                        checkSame(after.targets[target].points, before.targets[target].points);
                        checkSame(after.targets[target].normals, before.targets[target].normals);
                    }
                }
            }
            const Mesh& flag = meshOf(read, "Flag");
            BOOST_REQUIRE_EQUAL(flag.pointKeys.size(), 3U);
            for (std::size_t key = 0; key < 3; key++) {
                BOOST_CHECK_CLOSE(flag.pointKeys[key].time, scene.meshes[3].pointKeys[key].time, 0.01F);
                checkSame(flag.pointKeys[key].points, scene.meshes[3].pointKeys[key].points);
                checkSame(flag.pointKeys[key].normals, scene.meshes[3].pointKeys[key].normals);
            }
        }
    }
}

/**
 * OpenUSD plays the blend shapes a stage holds as the scene does: each mesh, baked by UsdSkel, has
 * its points where the targets and the weights of its node put them on every frame.
 **/
BOOST_AUTO_TEST_CASE(usd_plays_the_blend_shapes_written_test) {
    const Scene scene = deforming();
    BOOST_CHECK(writeFile(scene, "written/played.usda").empty());
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/played.usda");
    BOOST_REQUIRE(stage);
    // baking writes to each mesh, and an instance's cannot be written to
    for (const pxr::UsdPrim& prim : stage->Traverse()) {
        if (prim.IsInstance()) {
            prim.SetInstanceable(false);
        }
    }
    BOOST_REQUIRE(pxr::UsdSkelBakeSkinning(stage->Traverse()));

    std::size_t checked = 0;
    for (const pxr::UsdPrim& prim : stage->Traverse()) {
        if (!prim.IsA<pxr::UsdGeomMesh>()) {
            continue;
        }
        // the mesh is beneath its node, or beneath a child of it
        const std::string path = prim.GetPath().GetString();
        const auto holder = std::ranges::find_if(scene.nodes, [&path](const v3d::interchange::Node& node) { return path.starts_with("/root/" + node.name + "/"); });
        BOOST_REQUIRE_MESSAGE(holder != scene.nodes.end(), path);
        BOOST_TEST_CONTEXT(path) {
            for (int frame = 0; frame <= 24; frame++) {
                pxr::VtArray<pxr::GfVec3f> points;
                BOOST_REQUIRE(pxr::UsdGeomMesh(prim).GetPointsAttr().Get(&points, pxr::UsdTimeCode(frame)));
                const std::vector<glm::vec3> expected = pointsAt(scene, holder->name, static_cast<float>(frame) / 24.0F);
                BOOST_REQUIRE_EQUAL(points.size(), expected.size());
                for (std::size_t point = 0; point < points.size(); point++) {
                    checkNear(glm::vec3(points[point][0], points[point][1], points[point][2]), expected[point]);
                }
            }
        }
        checked++;
    }
    BOOST_CHECK_EQUAL(checked, 4U);
}

/**
 * Normals that part at a point's corners at any time are written on the corners at every time, and
 * a target that turns them moves the points alone, with a note.
 **/
BOOST_AUTO_TEST_CASE(usd_keeps_normals_on_the_corners_test) {
    Scene scene;
    scene.timeline = { .rate = 24.0F, .start = 0.0F, .end = 1.0F };
    scene.meshes = { blended("Flag"), blended("Face") };
    for (Mesh& mesh : scene.meshes) {
        required(mesh.normals).domain = Domain::Corner;
        required(mesh.normals).values.assign(8, glm::vec3(0.0F, 0.0F, 1.0F));
        for (auto& target : mesh.targets) {
            target.normals.assign(8, glm::vec3(0.0F));
        }
    }
    Mesh& flag = scene.meshes[0];
    flag.targets.clear();
    const std::vector<glm::vec3> facing = required(flag.normals).values;
    flag.pointKeys = { { .time = 0.0F, .points = flag.points, .normals = facing }, { .time = 1.0F, .points = flag.points, .normals = facing } };
    flag.pointKeys[1].points[4].z = 1.0F;
    flag.pointKeys[1].normals[4] = glm::vec3(1.0F, 0.0F, 0.0F);
    // only one of the corners at a point is turned
    scene.meshes[1].targets[0].normals[1] = glm::vec3(0.5F, 0.0F, 0.0F);
    scene.nodes = { holding("Flag", 0, {}, 0.0F), holding("Face", 1, { 0.5F, 0.0F }, 3.0F) };

    const std::vector<std::string> notes = writeFile(scene, "written/corners.usda");

    BOOST_CHECK_EQUAL(notes.size(), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "mesh Face has normals that differ at the corners of a point"), 1U);
    const Scene read = readFile("written/corners.usda").scene;
    const Mesh& after = meshOf(read, "Flag");
    BOOST_CHECK(required(after.normals).domain == Domain::Corner);
    BOOST_REQUIRE_EQUAL(after.pointKeys.size(), 2U);
    checkSame(after.pointKeys[1].normals, flag.pointKeys[1].normals);
    checkSame(meshOf(read, "Face").targets[0].points, scene.meshes[1].targets[0].points);
    BOOST_CHECK(meshOf(read, "Face").targets[0].normals.empty());
}

/**
 * A target and a material of one name, and names USD takes for no prim, are kept apart, and a mesh
 * of several materials keeps its targets. A mesh on a node that holds a camera keeps them too.
 **/
BOOST_AUTO_TEST_CASE(usd_names_targets_beside_materials_test) {
    Scene scene;
    scene.materials = { v3d::material::Material::make("Smile"), v3d::material::Material::make("Paint") };
    scene.meshes = { blended("Face") };
    scene.meshes[0].targets[1].name = "Brow down";
    scene.meshes[0].slots = { { .name = "Smile", .material = 0 }, { .name = "Paint", .material = 1 } };
    scene.meshes[0].faceSlots = { 0, 1 };
    scene.nodes = { holding("Face", 0, { 0.5F, 0.0F }, 0.0F) };
    scene.cameras.emplace_back();
    scene.nodes[0].camera = 0;
    boost::filesystem::create_directories("written");
    const auto written = v3d::interchange::usd::write(scene, "written/named.usda", 1.0, { .materialx = V3D_MATERIALX_LIBRARIES });
    BOOST_REQUIRE(written.has_value());
    v3d::interchange::usd::test::validate("written/named.usda");

    const Scene read = readFile("written/named.usda").scene;

    const Mesh& after = meshOf(read, "Face");
    BOOST_REQUIRE_EQUAL(after.targets.size(), 2U);
    BOOST_CHECK_EQUAL(after.targets[0].name, "Smile");
    BOOST_CHECK_EQUAL(after.targets[1].name, "Brow down");
    checkNear(after.targets[0].points[0], glm::vec3(0.0F, 0.0F, 0.5F));
    BOOST_CHECK(after.faceSlots == std::vector<std::int32_t>({ 0, 1 }));
    BOOST_CHECK(read.nodes[nodeCalled(read, "Face")].weights == std::vector<float>({ 0.5F, 0.0F }));
    BOOST_CHECK_EQUAL(read.nodes.size(), 2U);
}

/**
 * What a stage cannot hold of a mesh that deforms has a note. Targets beside keyed points do, and
 * a target, keyed points and weights that do not fit the mesh.
 **/
BOOST_AUTO_TEST_CASE(usd_notes_what_it_cannot_write_of_a_shape_test) {
    Scene scene;
    scene.timeline = { .rate = 24.0F, .start = 0.0F, .end = 1.0F };
    scene.meshes = { keyed("Both"), blended("Face"), keyed("Torn") };
    scene.meshes[0].targets = { { .name = "Smile", .points = std::vector<glm::vec3>(4, glm::vec3(0.0F)) } };
    scene.meshes[1].targets[1].points.pop_back();
    scene.meshes[2].pointKeys[1].points.pop_back();
    scene.nodes = { holding("Both", 0, {}, 0.0F), holding("Face", 1, { 0.5F }, 2.0F), holding("Torn", 2, {}, 6.0F) };
    scene.weightKeys = { keysOf(2, Channel::Interpolation::Linear) };

    const std::vector<std::string> notes = writeFile(scene, "written/unheld.usda");

    BOOST_CHECK_EQUAL(notesWith(notes, "mesh Both has targets and keyed points"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "target Frown of mesh Face does not hold one offset for each point"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "node Face does not hold one weight for each target"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "mesh Torn has keyed points that do not match its own"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "the keyed weights of node Torn do not match"), 1U);
    BOOST_CHECK_EQUAL(notes.size(), 5U);
    const Scene read = readFile("written/unheld.usda").scene;
    BOOST_CHECK(meshOf(read, "Both").targets.empty());
    BOOST_CHECK_EQUAL(meshOf(read, "Both").pointKeys.size(), 3U);
    BOOST_CHECK(meshOf(read, "Torn").pointKeys.empty());
}

/**
 * A skin is left out with a note, and the mesh that wears it is written with its targets.
 **/
BOOST_AUTO_TEST_CASE(usd_notes_a_skin_it_leaves_out_test) {
    const std::vector<std::string> notes = writeFile(following(), "written/unskinned.usda");

    BOOST_CHECK_EQUAL(notes.size(), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "node Body wears a skin, which is left out"), 1U);
    const Scene read = readFile("written/unskinned.usda").scene;
    BOOST_CHECK(read.skins.empty());
    BOOST_CHECK_EQUAL(meshOf(read, "Body").targets.size(), 2U);
}

/**
 * A left handed mesh's keyed normals are turned round with its faces, points whose count changes
 * are read at rest, and a blend shape with shapes in between is read without them. A skeleton of
 * several joints is still a node.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_what_it_can_of_a_shape_test) {
    const Imported imported = readFile("data/shape_forms.usda");
    const Scene& scene = imported.scene;

    const Mesh& turned = meshOf(scene, "Turned");
    BOOST_REQUIRE_EQUAL(turned.pointKeys.size(), 2U);
    checkSame(turned.pointKeys[1].normals, { { 0.0F, 0.0F, 1.0F }, { 0.0F, 1.0F, 0.0F }, { 1.0F, 0.0F, 0.0F } });
    BOOST_CHECK(meshOf(scene, "Growing").pointKeys.empty());
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "mesh Growing has other points or faces at other times"), 1U);

    const Mesh& arm = meshOf(scene, "Arm");
    BOOST_REQUIRE_EQUAL(arm.targets.size(), 2U);
    checkSame(arm.targets[0].points, { glm::vec3(0.0F), { 0.0F, 0.0F, 1.0F }, glm::vec3(0.0F) });
    checkSame(arm.targets[1].points, std::vector<glm::vec3>(3, glm::vec3(0.0F)));
    // the animation names the second alone
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "Arm")].weights == std::vector<float>({ 0.0F, 0.75F }));
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "blend shape Bend of mesh Arm has shapes in between"), 1U);
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "blend shape Odd of mesh Arm has offsets that do not match its points"), 1U);
    nodeCalled(scene, "Bones");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
