/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Channel.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/tests/Recorded.h>
#include <api/interchange/tests/Shapes.h>
#include <api/interchange/tests/Skins.h>
#include <api/interchange/usd/Usd.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdSkel/animation.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>
#include <pxr/usd/usdSkel/bindingAPI.h>
#include <pxr/usd/usdSkel/root.h>
#include <pxr/usd/usdSkel/skeleton.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Validate.h"

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::interchange::Channel;
using v3d::interchange::Imported;
using v3d::interchange::Light;
using v3d::interchange::Mesh;
using v3d::interchange::Node;
using v3d::interchange::Scene;
using v3d::interchange::mesh::Influences;
using v3d::interchange::skin::Skin;
using v3d::interchange::test::blended;
using v3d::interchange::test::checkNear;
using v3d::interchange::test::checkPlaces;
using v3d::interchange::test::checkRecorded;
using v3d::interchange::test::checkWeights;
using v3d::interchange::test::following;
using v3d::interchange::test::frameTimes;
using v3d::interchange::test::holding;
using v3d::interchange::test::nodeCalled;
using v3d::interchange::test::placesAt;
using v3d::interchange::test::standing;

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

boost::json::object documentOf(const std::string& path) {
    std::ifstream stream(path);
    const std::string text{ std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    return boost::json::parse(text).as_object();
}

std::size_t notesWith(const std::vector<std::string>& notes, const std::string& text) {
    return static_cast<std::size_t>(std::ranges::count_if(notes, [&text](const std::string& note) { return note.contains(text); }));
}

const Skin& skinOf(const Scene& scene, const std::string& node) {
    const Node& wearer = scene.nodes[nodeCalled(scene, node)];
    BOOST_REQUIRE_MESSAGE(wearer.skin, node + " wears no skin");
    return scene.skins[*wearer.skin];
}

/** How many prims of a schema a stage has. **/
template <typename Schema>
std::size_t countOf(const pxr::UsdStageRefPtr& stage) {
    std::size_t count = 0;
    for (const pxr::UsdPrim& prim : stage->Traverse()) {
        count += prim.IsA<Schema>() ? 1 : 0;
    }
    return count;
}

/**
 * Check that OpenUSD puts each point of the meshes a stage skins where a scene has it on every
 * frame.
 *
 * @param named the path of the mesh prim of each node to check
 **/
void checkBaked(const std::string& path, const Scene& scene, const std::vector<std::pair<std::string, std::string>>& named) {
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open(path);
    BOOST_REQUIRE(stage);
    BOOST_REQUIRE(pxr::UsdSkelBakeSkinning(stage->Traverse()));
    for (const auto& [node, at] : named) {
        const pxr::UsdGeomMesh mesh(stage->GetPrimAtPath(pxr::SdfPath(at)));
        BOOST_REQUIRE_MESSAGE(mesh, "no mesh is at " + at);
        for (int frame = 0; frame <= 24; frame++) {
            BOOST_TEST_CONTEXT(at << " on frame " << frame) {
                const pxr::UsdTimeCode code(frame);
                pxr::VtArray<pxr::GfVec3f> points;
                BOOST_REQUIRE(mesh.GetPointsAttr().Get(&points, code));
                const pxr::GfMatrix4d place = mesh.ComputeLocalToWorldTransform(code);
                const std::vector<glm::vec3> expected = placesAt(scene, node, static_cast<float>(frame) / 24.0F);
                BOOST_REQUIRE_EQUAL(points.size(), expected.size());
                for (std::size_t point = 0; point < points.size(); point++) {
                    const pxr::GfVec3f shown(place.Transform(points[point]));
                    checkNear(glm::vec3(shown[0], shown[1], shown[2]), expected[point]);
                }
            }
        }
    }
}

/** Two squares every point of which follows the first joint of a skin. **/
Mesh bound(const std::string& name) {
    Mesh mesh = blended(name);
    mesh.targets.clear();
    mesh.influences.assign(mesh.points.size(), { { .joint = 0, .weight = 1.0F } });
    return mesh;
}

/**
 * The rig of following() with more on it. Upper has a hand, past a node that is no joint, and the
 * hand holds a ring, from which a joint of another skin hangs. Lower holds a light. Coat is
 * bound to Upper at another pose than Body, with targets of the same names, and Glove at the
 * pose Body was. The rig moves as a whole, and so do the hand and the ring on it.
 **/
Scene dressed() {
    Scene scene = following();
    const auto add = [&scene](const std::string& name, std::optional<std::size_t> parent, const glm::vec3& position) {
        Node made;
        made.name = name;
        made.parent = parent;
        made.placement.position = position;
        scene.nodes.push_back(made);
        return scene.nodes.size() - 1;
    };
    const std::size_t cuff = add("Cuff", 2, { 0.0F, 0.75F, 0.0F });
    scene.nodes[cuff].placement.scale = glm::vec3(1.0F, 2.0F, 0.5F);
    const std::size_t hand = add("Hand", cuff, { 0.25F, 0.25F, 0.0F });
    const std::size_t ring = add("Ring", hand, { 0.0F, 0.5F, 0.0F });
    const std::size_t charm = add("Charm", ring, { 0.0F, -0.5F, 0.0F });
    const std::size_t coat = add("Coat", std::nullopt, { 4.0F, 0.0F, 0.0F });
    const std::size_t glove = add("Glove", 0, { 0.0F, 0.0F, 0.0F });
    const std::size_t tag = add("Tag", std::nullopt, { 0.0F, 3.0F, 0.0F });
    scene.lights.push_back({ .name = "Lamp", .type = Light::Type::Point, .intensity = 2.0F });
    scene.nodes[1].light = 0;

    scene.meshes.push_back(bound("RingMesh"));
    scene.meshes.back().influences.clear();
    scene.nodes[ring].mesh = 1;
    Mesh coatMesh = blended("CoatMesh");
    coatMesh.influences.assign(6, { { .joint = 0, .weight = 0.5F }, { .joint = 1, .weight = 0.5F } });
    scene.meshes.push_back(coatMesh);
    scene.nodes[coat].mesh = 2;
    scene.nodes[coat].skin = 1;
    scene.nodes[coat].weights = { 1.0F, 0.0F };
    scene.meshes.push_back(bound("GloveMesh"));
    scene.nodes[glove].mesh = 3;
    scene.nodes[glove].skin = 2;
    scene.meshes.push_back(bound("TagMesh"));
    scene.nodes[tag].mesh = 4;
    scene.nodes[tag].skin = 3;

    const glm::mat4 apart = glm::rotate(glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 2.0F, 0.0F)), 0.75F, glm::vec3(1.0F, 0.0F, 0.0F));
    const glm::mat4 shifted = glm::translate(glm::mat4(1.0F), glm::vec3(0.0F, 0.0F, 0.5F));
    scene.skins.push_back({ .name = "CoatSkin", .joints = { { .node = 2, .inverseBind = apart }, { .node = hand, .inverseBind = glm::inverse(apart) } } });
    // the mesh stood half a unit off Body's when the two were bound to one pose
    scene.skins.push_back({ .name = "GloveSkin", .joints = { { .node = hand }, { .node = 2, .inverseBind = scene.skins[0].joints[1].inverseBind * shifted },
        { .node = 1, .inverseBind = scene.skins[0].joints[0].inverseBind * shifted } } });
    scene.skins.push_back({ .name = "TagSkin", .joints = { { .node = charm } } });

    const auto slide = [&scene](std::size_t node, const glm::vec3& from, const glm::vec3& to) {
        Channel channel;
        channel.node = node;
        channel.path = Channel::Path::Translation;
        channel.times = { 0.0F, 1.0F };
        channel.values = { glm::vec4(from, 0.0F), glm::vec4(to, 0.0F) };
        scene.channels.push_back(channel);
    };
    slide(0, { 0.0F, 0.0F, 1.0F }, { 2.0F, 0.0F, 1.0F });
    slide(hand, { 0.25F, 0.25F, 0.0F }, { 0.25F, 1.25F, 0.0F });
    slide(ring, { 0.0F, 0.5F, 0.0F }, { 0.0F, 0.0F, 0.0F });
    slide(charm, { 0.0F, -0.5F, 0.0F }, { 1.0F, -0.5F, 0.0F });
    return scene;
}

/** Check that each node of a scene has the parent and stands, on each frame, as one written. **/
void checkNodes(const Scene& actual, const Scene& expected) {
    BOOST_CHECK_EQUAL(actual.nodes.size(), expected.nodes.size());
    for (std::size_t node = 0; node < expected.nodes.size(); node++) {
        BOOST_TEST_CONTEXT(expected.nodes[node].name) {
            const std::size_t read = nodeCalled(actual, expected.nodes[node].name);
            const std::optional<std::size_t> parent = actual.nodes[read].parent;
            BOOST_CHECK_EQUAL(parent ? actual.nodes[*parent].name : "", expected.nodes[node].parent ? expected.nodes[*expected.nodes[node].parent].name : "");
            checkNear(actual.nodes[read].placement.position, expected.nodes[node].placement.position);
            checkNear(actual.nodes[read].placement.scale, expected.nodes[node].placement.scale);
            BOOST_CHECK_EQUAL(actual.nodes[read].visible, expected.nodes[node].visible);
            BOOST_CHECK_EQUAL(actual.nodes[read].renders, expected.nodes[node].renders);
            for (const float time : frameTimes()) {
                const glm::mat4 found = standing(read, actual, time);
                const glm::mat4 wanted = standing(node, expected, time);
                for (glm::length_t column = 0; column < 4; column++) {
                    checkNear(glm::vec3(found[column]), glm::vec3(wanted[column]));
                }
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE(usd_skin_test)

/**
 * A skin Blender exported puts each point where Blender does as its bones turn, one with more
 * than four influences and one with none among them. The bones are beneath the armature, whose
 * data makes no node.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_blenders_skin_test) {
    const Imported read = readFile("data/skins.usda");
    const Scene& scene = read.scene;

    BOOST_CHECK_EQUAL(scene.nodes.size(), 7U);
    BOOST_REQUIRE_EQUAL(scene.skins.size(), 1U);
    BOOST_CHECK_EQUAL(scene.skins[0].joints.size(), 5U);
    BOOST_CHECK_EQUAL(scene.skins[0].name, "RigBones");
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "Bone0")].parent == std::optional(nodeCalled(scene, "Rig")));
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "Bone1")].parent == std::optional(nodeCalled(scene, "Bone0")));
    // the two bones that turn are keyed on their turn alone
    BOOST_CHECK_EQUAL(scene.channels.size(), 2U);
    const Node& arm = scene.nodes[nodeCalled(scene, "Arm")];
    BOOST_REQUIRE(arm.skin);
    const Mesh& mesh = scene.meshes[*arm.mesh];
    BOOST_CHECK(mesh.others.empty());
    BOOST_CHECK(std::ranges::any_of(mesh.influences, [](const Influences& influences) { return influences.size() == 5; }));
    BOOST_CHECK(mesh.influences[0].empty());
    BOOST_CHECK(scene.skins[0].method == Skin::Method::Linear);
    BOOST_CHECK(read.notes.empty());

    const boost::json::object shown = documentOf("data/skins.json");
    for (const auto& [frame, time] : { std::pair("1", 1.0F / 24.0F), std::pair("3", 3.0F / 24.0F), std::pair("5", 5.0F / 24.0F) }) {
        BOOST_TEST_CONTEXT("frame " << frame) {
            checkRecorded(shown.at(frame).as_array(), placesAt(scene, "Arm", time));
        }
    }
}

/**
 * A skin comes back as it was written, in each form of stage and in another unit: its joints and
 * their matrices, the shares of each point, and the point that follows none. What the writer
 * adds to the stage is not among the nodes read.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_a_skin_back_as_it_was_test) {
    const Scene scene = following();
    for (const auto& [path, unit] : { std::pair("written/skinned.usda", 1.0), std::pair("written/skinned.usdc", 0.01), std::pair("written/skinned.usdz", 1.0) }) {
        BOOST_TEST_CONTEXT(path) {
            BOOST_CHECK(writeFile(scene, path, unit).empty());

            const Scene read = readFile(path).scene;

            checkNodes(read, scene);
            BOOST_REQUIRE_EQUAL(read.skins.size(), 1U);
            BOOST_CHECK_EQUAL(read.skins[0].name, "BodySkin");
            BOOST_REQUIRE_EQUAL(read.skins[0].joints.size(), 2U);
            for (std::size_t joint = 0; joint < 2; joint++) {
                const Skin::Joint& after = read.skins[0].joints[joint];
                const Skin::Joint& before = scene.skins[0].joints[joint];
                BOOST_CHECK_EQUAL(read.nodes[after.node].name, scene.nodes[before.node].name);
                for (glm::length_t column = 0; column < 4; column++) {
                    checkNear(glm::vec3(after.inverseBind[column]), glm::vec3(before.inverseBind[column]));
                }
            }
            const std::vector<Influences>& after = read.meshes[0].influences;
            BOOST_CHECK(read.meshes[0].others.empty());
            BOOST_CHECK(after[1] == scene.meshes[0].influences[1]);
            BOOST_CHECK(after[3] == scene.meshes[0].influences[3]);
            BOOST_CHECK(after[4] == Influences({ { .joint = 1, .weight = 1.0F } }));
            BOOST_CHECK(after[5].empty());
            checkWeights(read, scene, frameTimes());
            checkPlaces(read, scene, "Body");
        }
    }
}

/**
 * OpenUSD puts each point of a skinned mesh where the scene has it on every frame, moved by its
 * targets first, whatever else the joints hold and however many poses they were bound at.
 **/
BOOST_AUTO_TEST_CASE(usd_plays_the_skins_written_test) {
    const Scene scene = dressed();
    BOOST_CHECK(writeFile(scene, "written/dressed.usda").empty());

    checkBaked("written/dressed.usda", scene, { { "Body", "/root/Rig/Body" }, { "Coat", "/root/Coat" }, { "Glove", "/root/Rig/Glove" }, { "Tag", "/root/Tag" } });

    // Coat was bound to a joint at another pose, and Glove to a joint of Body's at the same one.
    // The charm hangs from a node that is no joint, so its skeleton is one of its own
    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/dressed.usda");
    BOOST_CHECK_EQUAL(countOf<pxr::UsdSkelSkeleton>(stage), 3U);
    BOOST_CHECK_EQUAL(countOf<pxr::UsdSkelAnimation>(stage), 2U);
    BOOST_CHECK_EQUAL(countOf<pxr::UsdSkelRoot>(stage), 1U);
    // the ring holds the charm's skeleton, and stands on every frame where the hand has it
    // the hand has it
    const pxr::UsdGeomMesh ring(stage->GetPrimAtPath(pxr::SdfPath("/root/Rig/Lower/Hand/Ring/RingMesh")));
    BOOST_REQUIRE(ring);
    for (const int frame : { 0, 7, 24 }) {
        const pxr::GfVec3f place(ring.ComputeLocalToWorldTransform(pxr::UsdTimeCode(frame)).Transform(pxr::GfVec3f(1.0F, 1.0F, 0.0F)));
        checkNear({ place[0], place[1], place[2] }, placesAt(scene, "Ring", static_cast<float>(frame) / 24.0F)[2]);
    }
}

/**
 * Joints come back with what they hold and what is beneath them, and two skins that bind a joint
 * at two poses bind one node. A joint that is hidden is still so.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_back_what_joints_hold_test) {
    Scene scene = dressed();
    scene.nodes[nodeCalled(scene, "Cuff")].renders = false;
    scene.nodes[nodeCalled(scene, "Charm")].visible = false;
    scene.nodes[nodeCalled(scene, "Charm")].renders = false;
    BOOST_CHECK(writeFile(scene, "written/dressed.usdc", 0.01).empty());

    const Scene read = readFile("written/dressed.usdc").scene;

    checkNodes(read, scene);
    checkWeights(read, scene, frameTimes());
    BOOST_CHECK(read.nodes[nodeCalled(read, "Lower")].light.has_value());
    BOOST_CHECK(read.nodes[nodeCalled(read, "Ring")].mesh.has_value());
    BOOST_CHECK_EQUAL(read.skins.size(), 4U);
    BOOST_CHECK_EQUAL(skinOf(read, "Coat").joints[0].node, nodeCalled(read, "Upper"));
    BOOST_CHECK_EQUAL(skinOf(read, "Body").joints[1].node, nodeCalled(read, "Upper"));
    for (const std::string name : { "Body", "Coat", "Glove", "Tag" }) {
        checkPlaces(read, scene, name);
    }
}

/**
 * Two nodes that hold one mesh and wear skins each have it, and a third that wears none shares it
 * with no one. A skin that names joints with no ancestor in common is one skeleton at the top,
 * whose root is then the stage's own.
 **/
BOOST_AUTO_TEST_CASE(usd_two_skins_move_one_mesh_test) {
    Scene scene = following();
    Node extra;
    extra.name = "Extra";
    extra.placement.position = glm::vec3(3.0F, 0.0F, 0.0F);
    Node twin = holding("Twin", 0, { 0.0F, 1.0F }, 2.0F);
    twin.skin = 1;
    scene.nodes.push_back(extra);
    scene.nodes.push_back(twin);
    scene.nodes.push_back(holding("Plain", 0, { 1.0F, 0.0F }, 5.0F));
    scene.skins.push_back({ .name = "TwinSkin", .joints = { { .node = 2 }, { .node = 4 }, { .node = 0 } } });
    BOOST_CHECK(writeFile(scene, "written/skinned_twins.usda").empty());

    const Scene read = readFile("written/skinned_twins.usda").scene;

    checkNodes(read, scene);
    checkWeights(read, scene, frameTimes());
    BOOST_CHECK_EQUAL(skinOf(read, "Twin").joints.size(), 3U);
    BOOST_CHECK(!read.nodes[nodeCalled(read, "Plain")].skin);
    checkPlaces(read, scene, "Body");
    checkPlaces(read, scene, "Twin");
    checkBaked("written/skinned_twins.usda", scene, { { "Body", "/root/Rig/Body" }, { "Twin", "/root/Twin" } });
    BOOST_CHECK(pxr::UsdStage::Open("written/skinned_twins.usda")->GetPrimAtPath(pxr::SdfPath("/root")).IsA<pxr::UsdSkelRoot>());
}

/**
 * A mesh skinned by dual quaternions says so. One that follows the same skeleton by the linear
 * method says nothing, and each is read back with its own.
 **/
BOOST_AUTO_TEST_CASE(usd_writes_how_a_skin_blends_test) {
    Scene scene = following();
    Node twin = holding("Twin", 0, { 0.0F, 1.0F }, 2.0F);
    twin.skin = 1;
    scene.nodes.push_back(twin);
    scene.skins.push_back(scene.skins[0]);
    scene.skins[1].method = Skin::Method::DualQuaternion;
    BOOST_CHECK(writeFile(scene, "written/skinned_methods.usda").empty());

    const pxr::UsdStageRefPtr stage = pxr::UsdStage::Open("written/skinned_methods.usda");
    BOOST_CHECK_EQUAL(countOf<pxr::UsdSkelSkeleton>(stage), 1U);
    const auto said = [&stage](const char* path) { return pxr::UsdSkelBindingAPI(stage->GetPrimAtPath(pxr::SdfPath(path))).GetSkinningMethodAttr().HasAuthoredValue(); };
    BOOST_CHECK(said("/root/Twin"));
    BOOST_CHECK(!said("/root/Rig/Body"));
    const Scene read = readFile("written/skinned_methods.usda").scene;
    BOOST_CHECK(skinOf(read, "Twin").method == Skin::Method::DualQuaternion);
    BOOST_CHECK(skinOf(read, "Body").method == Skin::Method::Linear);
}

/**
 * A skeleton of one joint that a mesh with targets follows is read as a joint, though it stands
 * still. It is beneath the camera that holds it, which cannot be the root UsdSkel needs.
 **/
BOOST_AUTO_TEST_CASE(usd_keeps_a_skeleton_of_one_joint_test) {
    Scene scene;
    scene.timeline = { .rate = 24.0F, .start = 0.0F, .end = 1.0F };
    scene.cameras.emplace_back();
    Node view;
    view.name = "View";
    view.camera = 0;
    view.placement.position = glm::vec3(0.0F, 2.0F, 0.0F);
    Node bone;
    bone.name = "Bone";
    bone.parent = 0;
    bone.placement.scale = glm::vec3(0.3F);
    scene.meshes = { blended("FaceMesh") };
    scene.meshes[0].influences.assign(6, { { .joint = 0, .weight = 1.0F } });
    scene.skins = { { .name = "FaceSkin", .joints = { { .node = 1, .inverseBind = glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 0.0F, 0.0F)) } } } };
    scene.nodes = { view, bone, holding("Face", 0, { 0.5F, 0.0F }, 0.0F) };
    scene.nodes[2].skin = 0;
    scene.nodes[2].parent = 0;
    BOOST_CHECK(writeFile(scene, "written/skinned_one.usda").empty());

    const Scene read = readFile("written/skinned_one.usda").scene;

    checkNodes(read, scene);
    BOOST_CHECK(read.channels.empty());
    checkWeights(read, scene, { 0.0F });
    checkPlaces(read, scene, "Face");
}

/**
 * A skin that cannot be written is left out with a note, and its mesh is written at rest with its
 * targets. A skin no node wears is left out as well, and so are influences with no skin.
 **/
BOOST_AUTO_TEST_CASE(usd_notes_a_skin_it_cannot_write_test) {
    Scene scene = following();
    scene.meshes.push_back(bound("Loose"));
    scene.meshes.push_back(bound("Flat"));
    scene.nodes.push_back(holding("Loose", 1, {}, 5.0F));
    scene.nodes.push_back(holding("Flat", 2, {}, 8.0F));
    scene.nodes.back().skin = 1;
    scene.skins[0].joints.pop_back();
    scene.skins.push_back({ .name = "FlatSkin", .joints = { { .node = 1, .inverseBind = glm::scale(glm::mat4(1.0F), glm::vec3(1.0F, 1.0F, 0.0F)) } } });
    scene.skins.push_back({ .name = "Spare", .joints = { { .node = 1 } } });

    const std::vector<std::string> notes = writeFile(scene, "written/unskinned.usda");

    BOOST_CHECK_EQUAL(notes.size(), 4U);
    BOOST_CHECK_EQUAL(notesWith(notes, "node Body wears a skin that does not fit its mesh or the scene"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "node Flat wears a skin with a matrix that has no inverse"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "skin Spare is worn by no node"), 1U);
    BOOST_CHECK_EQUAL(notesWith(notes, "mesh Loose has influences, and no node that holds it wears a skin"), 1U);
    const Scene read = readFile("written/unskinned.usda").scene;
    BOOST_CHECK(read.skins.empty());
    BOOST_CHECK_EQUAL(read.meshes[*read.nodes[nodeCalled(read, "Body")].mesh].targets.size(), 2U);
}

/**
 * A skeleton with a place of its own is a node above its joints. One with no places at rest has
 * those of its bind, and a joint an animation keeps still elsewhere has one key. A mesh follows
 * joints whole, in an order of its own, and from where it was bound. What does not fit has a
 * note.
 **/
BOOST_AUTO_TEST_CASE(usd_reads_each_form_a_skeleton_takes_test) {
    const Imported imported = readFile("data/skeleton_forms.usda");
    const Scene& scene = imported.scene;

    const std::size_t bones = nodeCalled(scene, "Bones");
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "base")].parent == std::optional(bones));
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "tip")].parent == std::optional(bones));
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "mid")].parent == std::optional(nodeCalled(scene, "base")));
    checkNear(scene.nodes[nodeCalled(scene, "mid")].placement.position, { 0.0F, 2.0F, 0.0F });
    BOOST_REQUIRE_EQUAL(scene.channels.size(), 2U);
    for (const Channel& channel : scene.channels) {
        const bool tip = channel.node == nodeCalled(scene, "tip");
        BOOST_CHECK(channel.path == (tip ? Channel::Path::Translation : Channel::Path::Rotation));
        BOOST_CHECK_EQUAL(channel.times.size(), tip ? 1U : 2U);
    }

    const Mesh& plank = scene.meshes[*scene.nodes[nodeCalled(scene, "Plank")].mesh];
    BOOST_CHECK(plank.influences == std::vector<Influences>(3, { { .joint = 0, .weight = 0.25F }, { .joint = 1, .weight = 0.75F } }));
    BOOST_CHECK_EQUAL(skinOf(scene, "Plank").joints[0].node, nodeCalled(scene, "tip"));
    checkBaked("data/skeleton_forms.usda", scene, { { "Plank", "/Rig/Plank" } });

    // the two meshes name one skeleton and two methods, so each has a skin
    BOOST_CHECK(skinOf(scene, "Plank").method == Skin::Method::Linear);
    BOOST_CHECK(skinOf(scene, "Curl").method == Skin::Method::DualQuaternion);
    BOOST_CHECK_EQUAL(skinOf(scene, "Curl").joints.size(), 3U);
    BOOST_CHECK(scene.meshes[*scene.nodes[nodeCalled(scene, "Curl")].mesh].influences[2].empty());
    BOOST_CHECK(!scene.nodes[nodeCalled(scene, "Stray")].skin);
    BOOST_CHECK(!scene.nodes[nodeCalled(scene, "Loose")].skin);
    BOOST_CHECK(scene.nodes[nodeCalled(scene, "only")].parent == std::optional(nodeCalled(scene, "Rig")));
    BOOST_CHECK_EQUAL(imported.notes.size(), 4U);
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "node Stray wears a skin that does not fit"), 1U);
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "mesh Loose has joint influences that bind it to no skeleton"), 1U);
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "skeleton Tangled has joints that make no hierarchy"), 1U);
    BOOST_CHECK_EQUAL(notesWith(imported.notes, "animation Partial does not hold"), 1U);
}

/**
 * Blender puts each point of the skins that are written where the scene has it, moved by its
 * targets and its joints, as read_exports.py recorded it. The stage is in centimetres, which
 * Blender scales to its own metres as it turns the stage to its own z up.
 **/
BOOST_AUTO_TEST_CASE(blender_shows_the_skins_that_are_written_test) {
    const Scene scene = following();
    BOOST_CHECK(writeFile(scene, "written/blender_skins.usda", 0.01).empty());
    Scene top = scene;
    top.nodes[3].parent.reset();
    BOOST_CHECK(writeFile(top, "written/blender_skins_top.usda", 0.01).empty());

    const std::vector<std::pair<std::string, const Scene*>> files{ { "blender_skins.usda", &scene }, { "blender_skins_top.usda", &top } };
    for (const auto& [file, held] : files) {
        const boost::json::object recorded = documentOf("data/blender_skins_usd.json").at(file).as_object();
        BOOST_REQUIRE_EQUAL(recorded.size(), 1U);
        const boost::json::object& body = recorded.at("Body").as_object();
        BOOST_CHECK(body.at("keys") == boost::json::value({ "Basis", "Smile", "Frown" }));
        for (const auto& [frame, time] : { std::pair("0", 0.0F), std::pair("18", 0.75F), std::pair("24", 1.0F) }) {
            BOOST_TEST_CONTEXT(file << " on frame " << frame) {
                checkRecorded(body.at("points").as_object().at(frame).as_array(), placesAt(*held, "Body", time));
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
