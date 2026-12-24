/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/WeightKeys.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Mesh;
using v3d::interchange::Scene;
using v3d::interchange::test::blended;
using v3d::interchange::test::checkNear;
using v3d::interchange::test::checkWeights;
using v3d::interchange::test::deforming;
using v3d::interchange::test::frameTimes;
using v3d::interchange::test::holding;
using v3d::interchange::test::keyed;
using v3d::interchange::test::keysOf;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::weightsAt;
using v3d::material::test::required;

Imported readFile(const std::string& path) {
    const v3d::interchange::Read read = v3d::interchange::gltf::read(path, V3D_MATERIALX_LIBRARIES);
    BOOST_REQUIRE_MESSAGE(read, (read ? std::string() : read.error().describe()));
    return *read;
}

std::vector<std::string> writeFile(const Scene& scene, const std::string& path) {
    boost::filesystem::create_directories("written");
    const auto written = v3d::interchange::gltf::write(scene, path);
    BOOST_REQUIRE_MESSAGE(written, (written ? std::string() : written.error().describe()));
    return *written;
}

std::size_t notesWith(const std::vector<std::string>& notes, const std::string& text) {
    return static_cast<std::size_t>(std::ranges::count_if(notes, [&text](const std::string& note) { return note.contains(text); }));
}

/** The index of a mesh's point at a place, which the test requires to be there. **/
std::size_t pointAt(const Mesh& mesh, const glm::vec3& place) {
    const auto found = std::ranges::find_if(mesh.points, [&place](const glm::vec3& point) { return glm::length(point - place) < 0.0001F; });
    BOOST_REQUIRE(found != mesh.points.end());
    return static_cast<std::size_t>(found - mesh.points.begin());
}

BOOST_AUTO_TEST_SUITE(shape_test)

/**
 * Blender's shape keys are read as targets, with their names, offsets and weights, and the keys of
 * those. The mesh's points are those of its basis. A note names the targets and one the keys.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_blenders_shape_keys_test) {
    const Imported read = readFile("data/shapes.glb");
    const Scene& scene = read.scene;

    const std::size_t face = nodeCalled(scene, "Face");
    const Mesh& mesh = scene.meshes[*scene.nodes[face].mesh];
    BOOST_REQUIRE_EQUAL(mesh.targets.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.targets[0].name, "Smile");
    BOOST_CHECK_EQUAL(mesh.targets[1].name, "Frown");
    // Blender's z up becomes glTF's y up, and its y toward -z
    const std::size_t near = pointAt(mesh, glm::vec3(-1.0F, 0.0F, 1.0F));
    const std::size_t far = pointAt(mesh, glm::vec3(1.0F, 0.0F, -1.0F));
    for (std::size_t point = 0; point < mesh.points.size(); point++) {
        checkNear(mesh.targets[0].points[point], glm::vec3(0.0F, point == near ? 0.5F : 0.0F, 0.0F));
        checkNear(mesh.targets[1].points[point], glm::vec3(0.0F, point == far ? -0.25F : 0.0F, 0.0F));
    }
    BOOST_CHECK_EQUAL(mesh.targets[0].normals.size(), mesh.points.size());

    BOOST_REQUIRE_EQUAL(scene.nodes[face].weights.size(), 2U);
    BOOST_CHECK_SMALL(scene.nodes[face].weights[0], 0.0001F);
    BOOST_CHECK_CLOSE(scene.nodes[face].weights[1], 0.5F, 0.01F);
    BOOST_REQUIRE_EQUAL(scene.weightKeys.size(), 1U);
    BOOST_CHECK_EQUAL(scene.weightKeys[0].node, face);
    const float first = scene.weightKeys[0].times.front();
    BOOST_CHECK_CLOSE(scene.weightKeys[0].times.back() - first, 4.0F / 24.0F, 0.01F);
    BOOST_CHECK_CLOSE(weightsAt(scene, "Face", first + (1.0F / 24.0F))[0], 0.25F, 0.01F);
    BOOST_CHECK_CLOSE(weightsAt(scene, "Face", 1.0F)[0], 1.0F, 0.01F);
    BOOST_CHECK_CLOSE(weightsAt(scene, "Face", 1.0F)[1], 0.5F, 0.01F);

    BOOST_CHECK_EQUAL(notesWith(read.notes, "mesh FaceMesh has morph targets, and its points are read at rest"), 1U);
    BOOST_CHECK_EQUAL(notesWith(read.notes, "node Face has keyed morph weights, and its mesh is read at rest"), 1U);
    BOOST_CHECK(scene.meshes[*scene.nodes[nodeCalled(scene, "Flag")].mesh].targets.empty());
}

/**
 * Targets and weights come back as they were written, for each kind of interpolation, for a mesh of
 * two primitives, and for two nodes that hold one mesh at weights of their own.
 **/
BOOST_AUTO_TEST_CASE(gltf_writes_targets_back_as_they_were_test) {
    Scene scene = deforming();
    scene.materials = { v3d::material::Material::make("Paint") };
    scene.meshes[0].slots = { { .name = "Paint", .material = 0 } };
    scene.meshes[0].faceSlots = { 0, Mesh::NO_SLOT };
    BOOST_CHECK(writeFile(scene, "written/shapes.glb").empty());

    const Scene read = readFile("written/shapes.glb").scene;

    checkWeights(read, scene, frameTimes());
    BOOST_CHECK(read.nodes[nodeCalled(read, "First")].mesh == read.nodes[nodeCalled(read, "Second")].mesh);
    BOOST_REQUIRE_EQUAL(read.weightKeys.size(), 3U);
    BOOST_CHECK(read.weightKeys[1].interpolation == Channel::Interpolation::Step);
    BOOST_CHECK(read.weightKeys[2].inTangents == scene.weightKeys[2].inTangents);
    BOOST_CHECK(read.weightKeys[2].outTangents == scene.weightKeys[2].outTangents);
    for (const std::string name : { "Face", "Head", "First" }) {
        BOOST_TEST_CONTEXT(name) {
            const Mesh& after = read.meshes[*read.nodes[nodeCalled(read, name)].mesh];
            const Mesh& before = scene.meshes[*scene.nodes[nodeCalled(scene, name)].mesh];
            for (std::size_t point = 0; point < after.points.size(); point++) {
                const std::size_t source = pointAt(before, after.points[point]);
                for (std::size_t target = 0; target < 2; target++) {
                    checkNear(after.targets[target].points[point], before.targets[target].points[source]);
                    checkNear(after.targets[target].normals[point], before.targets[target].normals[source]);
                }
            }
        }
    }
}

/**
 * Two points in one place that a target moves apart are two glTF points.
 **/
BOOST_AUTO_TEST_CASE(gltf_points_a_target_parts_are_kept_apart_test) {
    Mesh mouth = blended("Mouth");
    // the second square has points of its own on the edge it shares
    mouth.points.insert(mouth.points.end(), { mouth.points[1], mouth.points[2] });
    mouth.indices = { 0, 1, 2, 3, 6, 4, 5, 7 };
    required(mouth.normals).values.resize(8, glm::vec3(0.0F, 0.0F, 1.0F));
    mouth.targets.resize(1);
    mouth.targets[0].points.assign(8, glm::vec3(0.0F));
    mouth.targets[0].points[6] = glm::vec3(0.5F, 0.0F, 0.0F);
    mouth.targets[0].points[7] = glm::vec3(0.5F, 0.0F, 0.0F);
    mouth.targets[0].normals.clear();
    Scene scene;
    scene.meshes = { mouth };
    scene.nodes = { holding("Mouth", 0, { 1.0F }, 0.0F) };
    BOOST_CHECK(writeFile(scene, "written/parted.glb").empty());

    const Mesh read = readFile("written/parted.glb").scene.meshes[0];

    BOOST_CHECK_EQUAL(read.points.size(), 8U);
    BOOST_CHECK(read.targets[0].normals.empty());
    float opened = 0.0F;
    for (const glm::vec3& offset : read.targets[0].points) {
        opened += offset.x;
    }
    BOOST_CHECK_CLOSE(opened, 1.0F, 0.01F);
}

/**
 * A mesh without normals is lit by its faces, so its targets turn each face's normal to that of the
 * face they make.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_target_turns_the_faces_of_a_flat_mesh_test) {
    Mesh ramp = keyed("Ramp");
    ramp.normals.reset();
    ramp.pointKeys.clear();
    ramp.targets = { { .name = "Lift", .points = { glm::vec3(0.0F), glm::vec3(0.0F), { 0.0F, 0.0F, 1.0F }, { 0.0F, 0.0F, 1.0F } } } };
    Scene scene;
    scene.meshes = { ramp };
    scene.nodes = { holding("Ramp", 0, {}, 0.0F) };
    BOOST_CHECK(writeFile(scene, "written/ramp.glb").empty());

    const Mesh read = readFile("written/ramp.glb").scene.meshes[0];

    BOOST_REQUIRE_EQUAL(read.targets[0].normals.size(), read.points.size());
    for (std::size_t point = 0; point < read.points.size(); point++) {
        checkNear(required(read.normals).values[point] + read.targets[0].normals[point], glm::normalize(glm::vec3(0.0F, -1.0F, 1.0F)));
    }
}

/**
 * Targets with no names are numbered, and a sparse accessor is read whole. A node's own weights are
 * taken before its mesh's. A pointer to all a node's weights is read as its channel would be.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_each_form_a_target_takes_test) {
    const Imported imported = readFile("data/morphs.gltf");
    const Scene& scene = imported.scene;

    const Mesh& mesh = scene.meshes[0];
    BOOST_REQUIRE_EQUAL(mesh.targets.size(), 2U);
    BOOST_CHECK_EQUAL(mesh.targets[0].name, "target");
    BOOST_CHECK_EQUAL(mesh.targets[1].name, "target_1");
    checkNear(mesh.targets[0].points[0], glm::vec3(0.0F));
    checkNear(mesh.targets[0].points[2], glm::vec3(0.0F, 0.0F, 2.0F));
    // the second target turns the normals and moves nothing
    checkNear(mesh.targets[1].points[2], glm::vec3(0.0F));
    BOOST_CHECK(mesh.targets[0].normals.empty());
    checkNear(mesh.targets[1].normals[1], glm::vec3(1.0F, 0.0F, 0.0F));

    BOOST_CHECK(scene.nodes[nodeCalled(scene, "Own")].weights == std::vector<float>({ 0.5F, 0.0F }));
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "Shared")].weights == std::vector<float>({ 0.0F, 1.0F }));
    BOOST_REQUIRE_EQUAL(scene.weightKeys.size(), 1U);
    BOOST_CHECK_EQUAL(scene.weightKeys[0].node, nodeCalled(scene, "Own"));
    BOOST_CHECK(scene.weightKeys[0].values == std::vector<float>({ 0.0F, 0.25F, 1.0F, 0.75F }));
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "/nodes/1/weights/0 are left out"), 1U);
}

/**
 * What glTF cannot hold of a mesh that deforms has a note: its keyed points, a target that does not
 * fit it, and weights that do not match its targets.
 **/
BOOST_AUTO_TEST_CASE(gltf_notes_what_it_cannot_write_of_a_shape_test) {
    Scene scene;
    scene.meshes = { keyed("Flag"), blended("Face") };
    scene.meshes[1].targets[1].points.pop_back();
    scene.nodes = { holding("Flag", 0, {}, 0.0F), holding("Face", 1, { 0.5F }, 2.0F) };
    scene.weightKeys = { keysOf(0, Channel::Interpolation::Linear) };

    const std::vector<std::string> notes = writeFile(scene, "written/unheld.glb");

    BOOST_CHECK_EQUAL(notesWith(notes, "mesh Flag has keyed points, which glTF cannot hold"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "target Frown of mesh Face does not hold one offset for each point"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "node Face does not hold one weight for each target"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "the keyed weights of node Flag do not match"), 1U);
    BOOST_CHECK_EQUAL(notes.size(), 4U);
    const Scene read = readFile("written/unheld.glb").scene;
    BOOST_CHECK(read.weightKeys.empty());
    BOOST_CHECK(read.nodes[nodeCalled(read, "Face")].weights == std::vector<float>({ 0.5F, 0.0F }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
