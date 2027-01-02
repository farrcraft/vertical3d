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
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/gltf/Gltf.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Scene.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/log/Logger.h>
#include <api/model/Model.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Camera;
using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Scene;
using v3d::interchange::clip::Clip;
using v3d::interchange::test::checkPlaces;
using v3d::interchange::test::deforming;
using v3d::interchange::test::following;
using v3d::interchange::test::frameTimes;
using v3d::interchange::test::keysOf;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::standing;

/** A turn about x in degrees, as Blender keyed it at a time in seconds. **/
struct Turn {
    float time;
    float degrees;
};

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

/** A turn about x as a channel holds it. **/
glm::vec4 turned(float degrees) {
    const glm::quat turn = glm::angleAxis(glm::radians(degrees), glm::vec3(1.0F, 0.0F, 0.0F));
    return { turn.x, turn.y, turn.z, turn.w };
}

/** Keys at the start, half way along and at the end of a second. **/
Channel keysFor(std::size_t node, Channel::Path path, Channel::Interpolation interpolation, const std::vector<glm::vec4>& values) {
    Channel channel;
    channel.node = node;
    channel.path = path;
    channel.interpolation = interpolation;
    channel.times = { 0.0F, 0.5F, 1.0F };
    channel.values = values;
    if (interpolation == Channel::Interpolation::CubicSpline) {
        channel.inTangents = { glm::vec4(0.0F), glm::vec4(0.5F, 0.0F, 0.0F, 0.0F), glm::vec4(0.0F, 1.0F, 0.0F, 0.0F) };
        channel.outTangents = { glm::vec4(0.25F, 0.0F, 0.0F, 0.0F), glm::vec4(0.0F, 0.0F, 2.0F, 0.0F), glm::vec4(0.0F) };
    }
    return channel;
}

/** A walk and a run that both key the two joints of following(), each in another way. **/
std::vector<Clip> gaits() {
    using Path = Channel::Path;
    using Interpolation = Channel::Interpolation;
    const glm::vec4 rest(0.0F, 1.0F, 0.0F, 0.0F);
    return { { .name = "Walk", .channels = { keysFor(1, Path::Rotation, Interpolation::Linear, { turned(0.0F), turned(40.0F), turned(-10.0F) }),
                                   keysFor(2, Path::Translation, Interpolation::CubicSpline, { rest, glm::vec4(0.5F, 1.0F, 0.0F, 0.0F), rest }) } },
        { .name = "Run", .channels = { keysFor(1, Path::Rotation, Interpolation::Step, { turned(0.0F), turned(70.0F), turned(-30.0F) }),
                             keysFor(2, Path::Translation, Interpolation::Linear, { rest, glm::vec4(0.0F, 1.5F, 0.0F, 0.0F), rest }) } } };
}

/** A scene whose own timeline is one of its clips. **/
Scene playing(Scene scene, const Clip& clip) {
    scene.channels = clip.channels;
    scene.weightKeys = clip.weightKeys;
    return scene;
}

/** Check that a clip turns a node as Blender keyed it. **/
void checkTurn(const Clip& clip, std::size_t node, const Turn& turn) {
    const auto found = std::ranges::find_if(clip.channels, [node](const Channel& channel) { return channel.node == node && channel.path == Channel::Path::Rotation; });
    BOOST_REQUIRE(found != clip.channels.end());
    const glm::vec4 value = v3d::interchange::sample(*found, turn.time);
    BOOST_CHECK_SMALL(1.0F - std::abs(glm::dot(value, turned(turn.degrees))), 0.0001F);
}

BOOST_AUTO_TEST_SUITE(clip_test)

/**
 * A walk and a run that Blender exported are two clips, each with every key, though both key the
 * same joints. Written again they are the same two, and the scene's own timeline is none of them.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_walk_and_a_run_are_two_clips_test) {
    const Scene scene = readFile("data/clips.glb").scene;

    BOOST_REQUIRE_EQUAL(scene.clips.size(), 2U);
    const Clip& walk = scene.clips[0];
    const Clip& run = scene.clips[1];
    BOOST_CHECK_EQUAL(walk.name, "Walk");
    BOOST_CHECK_EQUAL(run.name, "Run");
    BOOST_CHECK_EQUAL(walk.channels.size(), 6U);
    BOOST_CHECK_EQUAL(run.channels.size(), 6U);
    const std::size_t lower = nodeCalled(scene, "Lower");
    const std::size_t upper = nodeCalled(scene, "Upper");
    checkTurn(walk, lower, { .time = 0.5F, .degrees = 30.0F });
    checkTurn(walk, upper, { .time = 1.0F, .degrees = -20.0F });
    checkTurn(run, lower, { .time = 0.25F, .degrees = 60.0F });
    checkTurn(run, upper, { .time = 0.25F, .degrees = 0.0F });
    // the timeline plays the animations together, and the walk is the first to key each part
    BOOST_CHECK(scene.channels == walk.channels);

    BOOST_CHECK(writeFile(scene, "written/clips.glb").empty());
    const Imported again = readFile("written/clips.glb");
    BOOST_CHECK(again.notes.empty());
    BOOST_CHECK(again.scene.clips == scene.clips);
    BOOST_CHECK(again.scene.channels == scene.channels);
}

/**
 * The model a game loads has each clip by its name, and each joint stands where the scene has it as
 * the clip plays.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_game_plays_each_clip_test) {
    Scene scene = following();
    // a game's model holds no targets
    scene.meshes[0].targets.clear();
    scene.nodes[3].weights.clear();
    scene.weightKeys.clear();
    scene.clips = gaits();
    BOOST_CHECK(writeFile(scene, "written/clips_game.glb").empty());

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::asset::Manager manager("written", logger);
    v3d::asset::media::registerLoaders(manager, logger);
    const boost::shared_ptr<v3d::asset::media::kind::Model> loaded = manager.load<v3d::asset::media::kind::Model>("clips_game.glb").value_or(nullptr);
    BOOST_REQUIRE(loaded);
    const v3d::model::Model& model = *loaded->model();
    const v3d::animation::Skeleton& skeleton = model.skeleton();

    for (const Clip& clip : scene.clips) {
        BOOST_TEST_CONTEXT(clip.name) {
            const auto found = std::ranges::find(model.clips(), clip.name, &v3d::animation::Clip::name);
            BOOST_REQUIRE(found != model.clips().end());
            BOOST_CHECK_EQUAL(found->duration, 1.0F);
            const Scene expected = playing(scene, clip);
            for (const float time : frameTimes()) {
                v3d::animation::Pose pose = v3d::animation::rest(skeleton);
                v3d::animation::sample(*found, time, &pose);
                std::vector<glm::mat4> palette;
                v3d::animation::palette(skeleton, pose, &palette);
                for (std::size_t joint = 0; joint < scene.skins[0].joints.size(); joint++) {
                    const glm::mat4 wanted = standing(scene.skins[0].joints[joint].node, expected, time) * scene.skins[0].joints[joint].inverseBind;
                    for (glm::length_t column = 0; column < 4; column++) {
                        BOOST_CHECK_SMALL(glm::length(palette[joint][column] - wanted[column]), 0.0001F);
                    }
                }
            }
        }
    }
}

/**
 * A clip keeps step, linear and cubic keys as they are, of a node's parts, of its weights and of
 * its camera. The timeline of a scene that has clips alone stays empty.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_clip_keeps_each_kind_of_key_test) {
    using Path = Channel::Path;
    using Interpolation = Channel::Interpolation;
    Scene scene = deforming();
    Camera camera;
    camera.yfov = 1.0F;
    camera.clipping = glm::vec2(0.5F, 50.0F);
    scene.cameras = { camera };
    // the nodes are read parents first, so one at the top keeps its index
    scene.nodes[4].parent.reset();
    scene.nodes[4].camera = 0;
    scene.weightKeys.clear();
    const glm::vec4 one(1.0F, 1.0F, 1.0F, 0.0F);
    const glm::vec4 wide(0.5F, 50.0F, 0.0F, 0.0F);
    const glm::vec4 tight(1.0F, 20.0F, 0.0F, 0.0F);
    scene.clips = { { .name = "Talk", .channels = { keysFor(0, Path::Translation, Interpolation::Step, { one, one * 2.0F, one }),
                                          keysFor(1, Path::Rotation, Interpolation::Linear, { turned(0.0F), turned(45.0F), turned(90.0F) }),
                                          keysFor(2, Path::Scale, Interpolation::CubicSpline, { one, one * 0.5F, one }),
                                          keysFor(4, Path::Clipping, Interpolation::CubicSpline, { wide, tight, wide }) },
                        .weightKeys = { keysOf(0, Interpolation::Linear), keysOf(1, Interpolation::Step), keysOf(2, Interpolation::CubicSpline) } },
        { .name = "Blink", .weightKeys = { keysOf(0, Interpolation::Step) } } };
    // a clipping is two numbers, so its tangents are too
    for (std::vector<glm::vec4>* tangents : { &scene.clips[0].channels[3].inTangents, &scene.clips[0].channels[3].outTangents }) {
        for (glm::vec4& tangent : *tangents) {
            tangent.z = 0.0F;
        }
    }
    BOOST_CHECK(writeFile(scene, "written/clip_keys.glb").empty());

    const Imported read = readFile("written/clip_keys.glb");

    BOOST_CHECK(read.notes.empty());
    BOOST_CHECK(read.scene.clips == scene.clips);
    BOOST_CHECK(read.scene.channels.empty());
    BOOST_CHECK(read.scene.weightKeys.empty());
}

/**
 * A node at the top that only a clip moves still has its skinned mesh held by a node of its own,
 * since glTF ignores the place of a node with a skin. The clip's weights are of the node that holds
 * the mesh.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_clip_moves_a_node_that_wears_a_skin_test) {
    Scene scene = following();
    scene.nodes[3].parent.reset();
    scene.nodes[3].placement = {};
    Clip slide{ .name = "Slide", .channels = { keysFor(3, Channel::Path::Translation, Channel::Interpolation::Linear,
                                     { glm::vec4(0.0F), glm::vec4(0.0F, 2.0F, 0.0F, 0.0F), glm::vec4(0.0F, 4.0F, 0.0F, 0.0F) }) },
        .weightKeys = scene.weightKeys };
    scene.channels.clear();
    scene.weightKeys.clear();
    scene.clips = { slide };
    BOOST_CHECK(writeFile(scene, "written/clip_skin.gltf").empty());

    const Scene read = readFile("written/clip_skin.gltf").scene;

    BOOST_CHECK(!documentOf("written/clip_skin.gltf").at("nodes").as_array()[3].as_object().contains("skin"));
    BOOST_REQUIRE_EQUAL(read.clips.size(), 1U);
    BOOST_CHECK(read.clips == scene.clips);
    checkPlaces(playing(read, read.clips[0]), playing(scene, slide), "Body");
}

/**
 * A clip with no name is written as clip, and one that takes a name again is numbered when it is
 * read. A clip that keys nothing, or a lens its camera does not have, is left out with a note.
 **/
BOOST_AUTO_TEST_CASE(gltf_notes_a_clip_it_cannot_write_test) {
    Scene scene = following();
    const std::vector<Channel> moves = gaits()[0].channels;
    scene.clips = { { .channels = moves }, { .name = "Walk", .channels = moves }, { .name = "Walk", .channels = moves }, { .name = "Still" },
        { .name = "Zoom", .channels = { keysFor(0, Channel::Path::Yfov, Channel::Interpolation::Linear, std::vector<glm::vec4>(3, glm::vec4(1.0F))) } } };

    const std::vector<std::string> notes = writeFile(scene, "written/clip_names.gltf");

    const std::vector<std::string> expected{ "the clip Still keys nothing a file holds, so it is left out",
        "the keys of node Rig in the clip Zoom on a camera or light that cannot hold them are left out", "the clip Zoom keys nothing a file holds, so it is left out" };
    BOOST_TEST(notes == expected, boost::test_tools::per_element());
    std::vector<std::string> names;
    for (const Clip& clip : readFile("written/clip_names.gltf").scene.clips) {
        names.push_back(clip.name);
    }
    BOOST_TEST(names == std::vector<std::string>({ "clip", "Walk", "Walk_1" }), boost::test_tools::per_element());
}

/**
 * A scene with no clip has the one animation of its timeline, with no name, and reads back with no
 * clip.
 *
 * Passes before the change: no file had an animation of a clip, and this one has to stay as it was.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_scene_with_no_clip_is_written_as_it_was_test) {
    BOOST_CHECK(writeFile(following(), "written/clip_none.gltf").empty());

    const boost::json::object document = documentOf("written/clip_none.gltf");
    const boost::json::array& animations = document.at("animations").as_array();
    BOOST_REQUIRE_EQUAL(animations.size(), 1U);
    BOOST_CHECK(!animations[0].as_object().contains("name"));
    BOOST_CHECK_EQUAL(animations[0].at("channels").as_array().size(), 2U);
    BOOST_CHECK(readFile("written/clip_none.gltf").scene.clips.empty());
}

/**
 * An animation that keys a cut-out figure alone is one of the figure's clips, and none of the
 * scene's.
 *
 * Passes before the change: the scene had no clips, so none could hold a figure's keys.
 **/
BOOST_AUTO_TEST_CASE(gltf_a_figures_clip_is_none_of_the_scenes_test) {
    const Scene scene = readFile("data/rigs/figure.glb").scene;

    BOOST_REQUIRE_EQUAL(scene.figures.size(), 1U);
    BOOST_CHECK(!scene.figures[0].clips.empty());
    BOOST_CHECK(scene.clips.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
