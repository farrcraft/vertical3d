/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/asset/Manager.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/Loaders.h>
#include <api/interchange/Channel.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::mesh::Influences;
using v3d::interchange::test::blended;
using v3d::interchange::test::checkNear;
using v3d::interchange::test::checkWeights;
using v3d::interchange::test::following;
using v3d::interchange::test::frameTimes;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::placesAt;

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

boost::json::object documentOf(const std::string& path) {
    std::ifstream stream(path);
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    return boost::json::parse(text).as_object();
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

/**
 * Check that the mesh of a node read back stands where the one written does, at each frame. No two
 * points of the mesh written are in one place.
 **/
void checkPlaces(const Scene& actual, const Scene& expected, const std::string& name) {
    const Mesh& after = actual.meshes[*actual.nodes[nodeCalled(actual, name)].mesh];
    const Mesh& before = expected.meshes[*expected.nodes[nodeCalled(expected, name)].mesh];
    BOOST_TEST_CONTEXT(name) {
        BOOST_CHECK_EQUAL(after.points.size(), before.points.size());
        for (const float time : frameTimes()) {
            const std::vector<glm::vec3> found = placesAt(actual, name, time);
            const std::vector<glm::vec3> wanted = placesAt(expected, name, time);
            for (std::size_t point = 0; point < found.size(); point++) {
                checkNear(found[point], wanted[pointAt(before, after.points[point])]);
            }
        }
    }
}

/** Check that the points Blender showed at a frame are those of a mesh. **/
void checkRecorded(const boost::json::array& recorded, const std::vector<glm::vec3>& places) {
    std::vector<glm::vec3> shown;
    for (const boost::json::value& each : recorded) {
        const boost::json::array& at = each.as_array();
        shown.emplace_back(at[0].to_number<float>(), at[1].to_number<float>(), at[2].to_number<float>());
    }
    const auto within = [](const std::vector<glm::vec3>& all, const glm::vec3& place) {
        return std::ranges::any_of(all, [&place](const glm::vec3& each) { return glm::length(each - place) < 0.001F; });
    };
    for (const glm::vec3& place : places) {
        BOOST_CHECK_MESSAGE(within(shown, place), "Blender has no point at " << place.x << ", " << place.y << ", " << place.z);
    }
    for (const glm::vec3& place : shown) {
        BOOST_CHECK_MESSAGE(within(places, place), "Blender alone has a point at " << place.x << ", " << place.y << ", " << place.z);
    }
}

BOOST_AUTO_TEST_SUITE(skin_test)

/**
 * A skin Blender exported puts each point where Blender does as its bones turn, one with more than
 * four influences and one with none among them.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_blenders_skin_test) {
    const Imported read = readFile("data/skins.glb");
    const Scene& scene = read.scene;

    BOOST_REQUIRE_EQUAL(scene.skins.size(), 1U);
    // the five bones, and the joint Blender adds for a point in no group
    BOOST_CHECK_EQUAL(scene.skins[0].joints.size(), 6U);
    BOOST_CHECK_EQUAL(scene.skins[0].name, "Rig");
    const Node& arm = scene.nodes[nodeCalled(scene, "Arm")];
    BOOST_REQUIRE(arm.skin == std::optional<std::size_t>(0));
    const Mesh& mesh = scene.meshes[*arm.mesh];
    BOOST_REQUIRE_EQUAL(mesh.influences.size(), mesh.points.size());
    BOOST_CHECK(std::ranges::any_of(mesh.influences, [](const Influences& influences) { return influences.size() == 5; }));
    BOOST_CHECK_EQUAL(notesWith(read.notes, "node Arm is skinned, and its mesh is read at rest"), 1U);

    const boost::json::object shown = documentOf("data/skins.json");
    float first = scene.channels.front().times.front();
    for (const Channel& channel : scene.channels) {
        first = std::min(first, channel.times.front());
    }
    for (const auto& [frame, along] : { std::pair("1", 0.0F), std::pair("3", 2.0F), std::pair("5", 4.0F) }) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            checkRecorded(shown.at(frame).as_array(), placesAt(scene, "Arm", first + (along / 24.0F)));
        }
    }
}

/**
 * A skin comes back as it was written: its joints and their matrices, the shares of each point, and
 * the point that follows none. What the writer adds to the file is not among the nodes read.
 **/
BOOST_AUTO_TEST_CASE(gltf_writes_a_skin_back_as_it_was_test) {
    const Scene scene = following();
    BOOST_CHECK(writeFile(scene, "written/skinned.gltf").empty());

    const Scene read = readFile("written/skinned.gltf").scene;

    BOOST_REQUIRE_EQUAL(read.nodes.size(), scene.nodes.size());
    for (std::size_t node = 0; node < scene.nodes.size(); node++) {
        BOOST_CHECK_EQUAL(read.nodes[node].name, scene.nodes[node].name);
        BOOST_CHECK(read.nodes[node].parent == scene.nodes[node].parent);
        BOOST_CHECK(read.nodes[node].skin == scene.nodes[node].skin);
        checkNear(read.nodes[node].placement.position, scene.nodes[node].placement.position);
    }
    BOOST_REQUIRE_EQUAL(read.skins.size(), 1U);
    BOOST_CHECK(read.skins[0] == scene.skins[0]);
    const Mesh& after = read.meshes[0];
    BOOST_CHECK(after.influences[pointAt(after, { 2.0F, 1.0F, 0.0F })].empty());
    BOOST_CHECK(after.influences[pointAt(after, { 2.0F, 0.0F, 0.0F })] == Influences({ { .joint = 1, .weight = 1.0F } }));
    BOOST_CHECK(after.influences[pointAt(after, { 0.0F, 1.0F, 0.0F })] == Influences({ { .joint = 0, .weight = 0.25F }, { .joint = 1, .weight = 0.75F } }));
    checkWeights(read, scene, frameTimes());
    checkPlaces(read, scene, "Body");

    // glTF places the mesh by its joints alone, so it is held at the top and the weights with it
    const boost::json::object document = documentOf("written/skinned.gltf");
    const boost::json::array& nodes = document.at("nodes").as_array();
    BOOST_REQUIRE_EQUAL(nodes.size(), 5U);
    BOOST_CHECK(!nodes[3].as_object().contains("mesh"));
    BOOST_CHECK(nodes[4].as_object().contains("skin"));
    BOOST_CHECK(document.at("scenes").as_array()[0].as_object().at("nodes") == boost::json::value({ 0, 4 }));
}

/**
 * A node that glTF would place no other way keeps its own mesh and skin, and no joint is added for
 * points that all have influences.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_node_at_the_top_holds_its_own_skin_test) {
    Scene scene = following();
    scene.nodes[3].parent.reset();
    scene.nodes[3].placement = {};
    scene.meshes[0].influences[5] = { { .joint = 0, .weight = 1.0F } };
    BOOST_CHECK(writeFile(scene, "written/skinned_top.gltf").empty());

    const boost::json::object document = documentOf("written/skinned_top.gltf");
    BOOST_REQUIRE_EQUAL(document.at("nodes").as_array().size(), 4U);
    BOOST_CHECK(document.at("nodes").as_array()[3].as_object().contains("skin"));
    BOOST_CHECK(document.at("skins").as_array()[0].as_object().at("joints") == boost::json::value({ 1, 2 }));
    checkPlaces(readFile("written/skinned_top.gltf").scene, scene, "Body");
}

/**
 * Two nodes that hold one mesh each keep their skin, though one skin has more joints and the two
 * have no ancestor in common. Each has its own place for a point that follows no joint. A node that
 * is keyed or hidden is still so.
 **/
BOOST_AUTO_TEST_CASE(gltf_two_skins_move_one_mesh_test) {
    Scene scene = following();
    Node extra;
    extra.name = "Extra";
    extra.placement.position = glm::vec3(3.0F, 0.0F, 0.0F);
    Node twin;
    twin.name = "Twin";
    twin.visible = false;
    twin.renders = false;
    twin.mesh = 0;
    twin.skin = 1;
    twin.weights = { 0.0F, 1.0F };
    scene.nodes.push_back(extra);
    scene.nodes.push_back(twin);
    // the second joint of this skin is at the top of the scene, and the first beneath the rig
    scene.skins.push_back({ .name = "TwinSkin", .joints = { { .node = 2 }, { .node = 4 }, { .node = 0 } } });
    Channel slide;
    slide.node = 5;
    slide.path = Channel::Path::Translation;
    slide.times = { 0.0F, 1.0F };
    slide.values = { glm::vec4(0.0F), glm::vec4(0.0F, 4.0F, 0.0F, 0.0F) };
    scene.channels.push_back(slide);
    BOOST_CHECK(writeFile(scene, "written/skinned_twins.glb").empty());

    const Scene read = readFile("written/skinned_twins.glb").scene;

    BOOST_CHECK_EQUAL(read.nodes.size(), scene.nodes.size());
    BOOST_CHECK_EQUAL(read.meshes.size(), 1U);
    BOOST_REQUIRE_EQUAL(read.skins.size(), 2U);
    BOOST_CHECK_EQUAL(read.skins[*read.nodes[nodeCalled(read, "Twin")].skin].joints.size(), 3U);
    for (const std::string name : { "Rig", "Extra", "Twin" }) {
        BOOST_CHECK(!read.nodes[nodeCalled(read, name)].parent);
    }
    BOOST_CHECK(!read.nodes[nodeCalled(read, "Twin")].visible);
    checkPlaces(read, scene, "Body");
    checkPlaces(read, scene, "Twin");
}

/**
 * A point of more than four influences keeps the four largest, whose weights then sum to one.
 **/
BOOST_AUTO_TEST_CASE(gltf_writes_the_four_largest_influences_test) {
    Scene scene = following();
    for (std::size_t each = 0; each < 3; each++) {
        Node finger;
        finger.name = "Finger" + std::to_string(each);
        finger.parent = 2;
        scene.skins[0].joints.push_back({ .node = scene.nodes.size() });
        scene.nodes.push_back(finger);
    }
    scene.meshes[0].influences[0] = { { .joint = 0, .weight = 0.2F }, { .joint = 1, .weight = 0.05F }, { .joint = 2, .weight = 0.4F },
        { .joint = 3, .weight = 0.1F }, { .joint = 4, .weight = 0.1F } };

    const std::vector<std::string> notes = writeFile(scene, "written/skinned_many.glb");

    BOOST_CHECK_EQUAL(notes.size(), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "mesh BodyMesh has 1 points of more than 4 influences"), 1U);
    const Mesh read = readFile("written/skinned_many.glb").scene.meshes[0];
    const Influences& kept = read.influences[pointAt(read, glm::vec3(0.0F))];
    BOOST_REQUIRE_EQUAL(kept.size(), 4U);
    BOOST_CHECK_EQUAL(kept[1].joint, 2U);
    BOOST_CHECK_CLOSE(kept[0].weight, 0.25F, 0.01F);
    BOOST_CHECK_CLOSE(kept[1].weight, 0.5F, 0.01F);
    BOOST_CHECK_CLOSE(kept[2].weight + kept[3].weight, 0.25F, 0.01F);
}

/**
 * A skin that does not fit its node is left out with a note, and the mesh is written where the node
 * stands. A skin no node wears is left out as well, and so are influences with no skin.
 **/
BOOST_AUTO_TEST_CASE(gltf_notes_a_skin_it_cannot_write_test) {
    Scene scene = following();
    scene.weightKeys.clear();
    scene.meshes.push_back(blended("Loose"));
    scene.meshes[1].influences.assign(6, { { .joint = 0, .weight = 1.0F } });
    scene.nodes.push_back(v3d::interchange::test::holding("Loose", 1, {}, 5.0F));
    scene.skins[0].joints.pop_back();
    scene.skins.push_back({ .name = "Spare", .joints = { { .node = 1 } } });

    const std::vector<std::string> notes = writeFile(scene, "written/unskinned.gltf");

    BOOST_CHECK_EQUAL(notes.size(), 3U);
    BOOST_CHECK_EQUAL(notesWith(notes, "node Body wears a skin that does not fit its mesh or the scene"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "skin Spare is worn by no node"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "mesh Loose has influences, and no node that holds it wears a skin"), 1U);
    BOOST_CHECK(!documentOf("written/unskinned.gltf").contains("skins"));
    const Scene read = readFile("written/unskinned.gltf").scene;
    BOOST_CHECK(read.nodes[nodeCalled(read, "Body")].mesh.has_value());
    BOOST_CHECK(read.meshes[0].influences.empty());
}

/**
 * A skin with no matrices binds each joint by the identity. One with too few, or with a joint
 * outside the scene, is left out with a note. Two weights of one joint add, and what the writer
 * marks its own nodes with means nothing in a file another tool made.
 **/
BOOST_AUTO_TEST_CASE(gltf_reads_each_form_a_skin_takes_test) {
    const Imported imported = readFile("data/skins.gltf");
    const Scene& scene = imported.scene;

    BOOST_REQUIRE_EQUAL(scene.skins.size(), 1U);
    BOOST_CHECK(scene.skins[0].joints[0].inverseBind == glm::mat4(1.0F));
    BOOST_CHECK_EQUAL(scene.skins[0].joints[0].node, nodeCalled(scene, "First"));
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "Plain")].skin == std::optional<std::size_t>(0));
    const Mesh& mesh = scene.meshes[0];
    BOOST_REQUIRE_EQUAL(mesh.influences.size(), 3U);
    BOOST_REQUIRE_EQUAL(mesh.influences[1].size(), 1U);
    BOOST_CHECK_CLOSE(mesh.influences[1][0].weight, 1.0F, 0.01F);
    BOOST_CHECK(mesh.influences[2].empty());
    for (const std::string name : { "Short", "Outside" }) {
        BOOST_CHECK(!scene.nodes[nodeCalled(scene, name)].skin);
        BOOST_CHECK_EQUAL(notesWith(imported.notes, "node " + name + " wears a skin that does not fit"), 1U);
    }
    BOOST_CHECK(!scene.nodes[nodeCalled(scene, "Keeper")].mesh);
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "First")].parent == std::optional<std::size_t>(nodeCalled(scene, "Above")));
}

/**
 * The skeleton and the influences a game loads from a written file put each point where the scene
 * has it, as the clip plays.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_game_poses_what_is_written_test) {
    Scene scene = following();
    // a game's model holds no targets
    scene.meshes[0].targets.clear();
    scene.nodes[3].weights.clear();
    scene.weightKeys.clear();
    BOOST_CHECK(writeFile(scene, "written/skinned_game.glb").empty());

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager("written", logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Model> loaded = manager.load<v3d::asset::media::kind::Model>("skinned_game.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    const v3d::model::Model& model = *loaded->model();

    // the two joints, and the node that holds the mesh for the point that follows neither
    const v3d::animation::Skeleton& skeleton = model.skeleton();
    BOOST_REQUIRE_EQUAL(skeleton.joints.size(), 3U);
    for (std::size_t joint = 0; joint < 2; joint++) {
        BOOST_CHECK_EQUAL(skeleton.joints[joint].name, scene.nodes[scene.skins[0].joints[joint].node].name);
        BOOST_CHECK(skeleton.joints[joint].inverseBind == scene.skins[0].joints[joint].inverseBind);
    }
    BOOST_REQUIRE_EQUAL(model.influences().size(), model.vertices().size());
    BOOST_REQUIRE_EQUAL(model.clips().size(), 1U);
    for (const float time : frameTimes()) {
        v3d::animation::Pose pose = v3d::animation::rest(skeleton);
        v3d::animation::sample(model.clips()[0], time, &pose);
        std::vector<glm::mat4> palette;
        v3d::animation::palette(skeleton, pose, &palette);
        const std::vector<glm::vec3> expected = placesAt(scene, "Body", time);
        for (std::size_t vertex = 0; vertex < model.vertices().size(); vertex++) {
            const v3d::model::Model::Influence& influence = model.influences()[vertex];
            const glm::vec3& at = model.vertices()[vertex].position;
            glm::vec4 place(0.0F);
            for (glm::length_t each = 0; each < 4; each++) {
                place += influence.weights[each] * (palette[influence.joints[each]] * glm::vec4(at, 1.0F));
            }
            checkNear(glm::vec3(place), expected[pointAt(scene.meshes[0], at)]);
        }
    }
}

/**
 * Blender puts each point of a skin that is written where the scene has it, moved by its targets
 * and its joints, as read_exports.py recorded it.
 **/
BOOST_AUTO_TEST_CASE(blender_shows_a_skin_that_is_written_test) {
    const Scene scene = following();
    BOOST_CHECK(writeFile(scene, "written/blender_skins.glb").empty());

    const boost::json::object recorded = documentOf("data/blender_skins.json").at("blender_skins.glb").as_object();
    BOOST_REQUIRE_EQUAL(recorded.size(), 1U);
    // Blender names the object after the mesh
    const boost::json::object& body = recorded.at("BodyMesh").as_object();
    for (const auto& [frame, time] : { std::pair("0", 0.0F), std::pair("18", 0.75F), std::pair("24", 1.0F) }) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            checkRecorded(body.at("points").as_object().at(frame).as_array(), placesAt(scene, "Body", time));
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
