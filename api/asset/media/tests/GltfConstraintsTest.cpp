/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LoadedGlb.h"

#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Transform.h>
#include <api/asset/media/kind/Model.h>
#include <api/model/Model.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

namespace kind = v3d::asset::media::kind;
namespace json = boost::json;
using fixtures::animationOf;
using fixtures::extensionOf;
using fixtures::loadChanged;
using fixtures::loadFrom;
using fixtures::refused;
using v3d::animation::Clip;
using v3d::animation::Skeleton;
using v3d::animation::constraint::ChainIk;
using v3d::animation::constraint::Ik;
using v3d::animation::constraint::Keys;
using v3d::animation::constraint::Layout;
using v3d::animation::constraint::Mapping;
using v3d::animation::constraint::Path;
using v3d::animation::constraint::Physics;
using v3d::animation::constraint::Slider;
using v3d::animation::constraint::Space;
using v3d::animation::constraint::Transform;

// a leg bent by IK, a sword held by a transform constraint, a tail on a path and an ear on a
// spring. Its clip keys the sword's weight and resets the ear. The second file is the poses Blender
// solves them to - api/asset/tests/generators/make_constraint_fixture.py, run in Blender
const char* const CONSTRAINED = "skins/constrained.glb";
const char* const POSES = "data/skins/constrained_poses.json";

// the file's constraints, in the order it lists them
constexpr std::size_t LEG = 0;
constexpr std::size_t SWORD = 1;
constexpr std::size_t TAIL = 2;
constexpr std::size_t EAR = 3;

// how far a joint may be from where Blender has it. Blender's IK and its curve are each worked out
// to about a thousandth
constexpr float NEAR = 0.004F;

boost::shared_ptr<v3d::model::Model> constrained() {
    const auto asset = loadFrom<kind::Model>("data", CONSTRAINED);
    BOOST_REQUIRE_MESSAGE(asset.has_value(), (asset.has_value() ? std::string() : asset.error().reason));
    return (*asset)->model();
}

boost::shared_ptr<v3d::model::Model> changed(const fixtures::Change& change) {
    const auto asset = loadChanged<kind::Model>(CONSTRAINED, change);
    BOOST_REQUIRE_MESSAGE(asset.has_value(), (asset.has_value() ? std::string() : asset.error().reason));
    return (*asset)->model();
}

/** One of a skeleton's constraints, as the kind it should be. **/
template <typename T>
const T::Settings& settingsOf(const Skeleton& skeleton, std::size_t index) {
    BOOST_REQUIRE(index < skeleton.constraints.size());
    const T* found = dynamic_cast<const T*>(skeleton.constraints[index].get());
    BOOST_REQUIRE_MESSAGE(found != nullptr, "constraint " << index << " is of another kind");
    return found->settings();
}

std::uint16_t jointNamed(const Skeleton& skeleton, const std::string& name) {
    const auto found = std::find_if(skeleton.joints.begin(), skeleton.joints.end(), [&name](const Skeleton::Joint& joint) { return joint.name == name; });
    BOOST_REQUIRE_MESSAGE(found != skeleton.joints.end(), "no joint is named " << name);
    return static_cast<std::uint16_t>(found - skeleton.joints.begin());
}

json::array& constraintsOf(json::object& document) {
    return extensionOf(document)["constraints"].as_array();
}

json::object& constraintAt(json::object& document, std::size_t index) {
    return constraintsOf(document)[index].as_object();
}

/** Put a constraint, given as JSON, after the file's own. **/
void add(json::object& document, const std::string& constraint) {
    constraintsOf(document).push_back(json::parse(constraint));
}

/** The node of a name. **/
std::int64_t nodeNamed(json::object& document, const std::string& name) {
    const json::array& nodes = document["nodes"].as_array();
    for (std::size_t index = 0; index < nodes.size(); index++) {
        if (nodes[index].as_object().at("name").as_string() == name) {
            return static_cast<std::int64_t>(index);
        }
    }
    BOOST_FAIL("no node is named " << name);
    return 0;
}

/** The sampler that keys a part of a node's transform. **/
std::int64_t samplerOf(json::object& document, const std::string& node, const std::string& path) {
    const std::int64_t index = nodeNamed(document, node);
    for (const json::value& channel : animationOf(document, 0)["channels"].as_array()) {
        const json::object& target = channel.at("target").as_object();
        if (target.at("path").as_string() == path && target.contains("node") && target.at("node").to_number<std::int64_t>() == index) {
            return channel.at("sampler").to_number<std::int64_t>();
        }
    }
    BOOST_FAIL("nothing keys the " << path << " of " << node);
    return 0;
}

/** Key a field of a constraint with the keys of another channel. **/
void keyWith(json::object& document, const std::string& pointer, std::int64_t sampler) {
    json::object target{ { "path", "pointer" }, { "extensions", { { "KHR_animation_pointer", { { "pointer", "/extensions/V3D_rig/constraints/" + pointer } } } } } };
    animationOf(document, 0)["channels"].as_array().push_back(json::object{ { "sampler", sampler }, { "target", target } });
}

bool close(const glm::vec3& left, const glm::vec3& right) {
    return glm::distance(left, right) < 1e-4F;
}

/**
 * The fixture's constraints are read as the script set them up in Blender, in the order it wrote
 * them.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_from_blender_test) {
    const auto model = constrained();
    const Skeleton& skeleton = model->skeleton();
    BOOST_REQUIRE_EQUAL(skeleton.constraints.size(), 4U);

    const Ik::Settings& leg = settingsOf<Ik>(skeleton, LEG);
    BOOST_TEST(leg.name == "leg");
    BOOST_TEST(leg.first == jointNamed(skeleton, "thigh"));
    BOOST_REQUIRE(leg.second.has_value());
    BOOST_TEST(leg.second.value_or(0) == jointNamed(skeleton, "shin"));
    BOOST_TEST(leg.target == jointNamed(skeleton, "heel"));
    BOOST_REQUIRE(leg.pole.has_value());
    BOOST_TEST(leg.pole.value_or(0) == jointNamed(skeleton, "knee"));
    BOOST_TEST(close(leg.tip, glm::vec3(0.0F, 0.961769F, 0.0F)));
    BOOST_TEST(leg.weight == 1.0F);

    const Transform::Settings& sword = settingsOf<Transform>(skeleton, SWORD);
    BOOST_TEST(sword.joints == std::vector<std::uint16_t>{ jointNamed(skeleton, "sword") });
    BOOST_TEST(sword.target == jointNamed(skeleton, "hand"));
    BOOST_TEST(sword.weight == 0.0F);

    const Path::Settings& tail = settingsOf<Path>(skeleton, TAIL);
    const std::vector<std::uint16_t> links{ jointNamed(skeleton, "tail.0"), jointNamed(skeleton, "tail.1"), jointNamed(skeleton, "tail.2"),
        jointNamed(skeleton, "tail.end") };
    BOOST_TEST(tail.joints == links);
    BOOST_TEST(tail.target == jointNamed(skeleton, "rail"));
    BOOST_TEST((tail.layout.turn == Layout::Turn::Chain));
    BOOST_TEST(!tail.curve.closed);

    const Physics::Settings& ear = settingsOf<Physics>(skeleton, EAR);
    BOOST_TEST(ear.joint == jointNamed(skeleton, "ear"));
    BOOST_TEST(close(ear.tip, glm::vec3(0.0F, 0.4F, 0.0F)));
    BOOST_TEST(ear.tuning.strength == 60.0F);
    BOOST_TEST(ear.tuning.damping == 6.0F);
    BOOST_TEST(ear.tuning.gravity == 2.0F);
    BOOST_TEST(ear.tuning.mass == 1.0F);

    const Keys& keys = model->clips()[0].constraints;
    BOOST_REQUIRE_EQUAL(keys.numbers.size(), 1U);
    BOOST_TEST(keys.numbers[0].constraint == SWORD);
    BOOST_TEST(keys.numbers[0].index == 0U);
    BOOST_TEST((keys.numbers[0].times == std::vector<float>{ 0.0F, 0.5F, 1.0F }));
    BOOST_TEST((keys.numbers[0].values == std::vector<float>{ 0.0F, 0.25F, 1.0F }));
    BOOST_REQUIRE_EQUAL(keys.resets.size(), 1U);
    BOOST_TEST(keys.resets[0].time == 0.5F);
    BOOST_TEST(keys.resets[0].constraint.value_or(0) == EAR);
}

/**
 * The clip plays, and its constraints solve, to the poses Blender has at the same times. The jaw's
 * limit is in its keys.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_solve_as_blender_test) {
    const auto model = constrained();
    const Skeleton& skeleton = model->skeleton();
    boost::filesystem::ifstream in(POSES);
    const json::value poses = json::parse(in);
    const json::array& times = poses.at("times").as_array();
    const json::array& joints = poses.at("joints").as_array();
    BOOST_REQUIRE_EQUAL(times.size(), 7U);
    // the ear, whose spring Blender does not have, and the end of the tail are left out
    BOOST_REQUIRE_EQUAL(joints.size() + 2, skeleton.joints.size());
    for (std::size_t at = 0; at < times.size(); at++) {
        v3d::animation::Pose pose = v3d::animation::rest(skeleton);
        v3d::animation::sample(model->clips()[0], times[at].to_number<float>(), &pose);
        v3d::animation::Solved solved;
        v3d::animation::solve(skeleton, pose, &solved);
        for (std::size_t joint = 0; joint < joints.size(); joint++) {
            const std::string name(joints[joint].as_string());
            const json::array& matrix = poses.at("matrices").as_array()[at].as_array()[joint].as_array();
            const glm::mat4& world = solved.world(jointNamed(skeleton, name));
            for (glm::length_t column = 0; column < 4; column++) {
                glm::vec3 wanted(0.0F);
                for (glm::length_t row = 0; row < 3; row++) {
                    wanted[row] = matrix[(static_cast<std::size_t>(column) * 4) + static_cast<std::size_t>(row)].to_number<float>();
                }
                const float apart = glm::distance(glm::vec3(world[column]), wanted);
                BOOST_TEST(apart < NEAR, name << "'s column " << column << " at time " << at << " is " << apart << " from Blender's");
            }
        }
    }
}

/**
 * The kinds Blender's fixture has none of are read with their fields, and each field left out is
 * what the constraint's settings have for it. Where a joint stands at rest is worked out.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_every_kind_test) {
    const auto model = changed([](json::object& document) {
        const std::string sword = std::to_string(nodeNamed(document, "sword"));
        const std::string hand = std::to_string(nodeNamed(document, "hand"));
        const std::string jaw = std::to_string(nodeNamed(document, "jaw"));
        add(document, R"({"type":"mapping","name":"nod","source":)" + hand + R"(,"sourceProperty":"rotationX","sourceSpace":"world","joint":)" + jaw +
            R"(,"jointProperty":"scaleZ","inputStart":1,"inputEnd":2,"outputStart":3,"outputEnd":4,"add":true,"clamp":false,"on":false})");
        add(document, R"({"type":"slider","name":"blink","animation":0,"source":)" + hand +
            R"(,"sourceProperty":"translationY","reference":0.5,"time":0.25,"timeStart":0.1,"timeEnd":0.9,"loop":true,"weight":0.5})");
        add(document, R"({"type":"transform","joints":[)" + sword + R"(],"target":)" + hand +
            R"(,"targetSpace":"local","jointSpace":"local","translation":[0,1,0.5],"rotation":0.5,"scale":[0,0,0],"offsetTranslation":[1,2,3],)"
            R"("offsetRotation":[1,0,0,0],"offsetScale":[2,2,2],"add":true})");
        const json::object bare{ { "type", "mapping" }, { "source", nodeNamed(document, "hand") }, { "joint", nodeNamed(document, "jaw") } };
        constraintsOf(document).push_back(bare);
    });
    const Skeleton& skeleton = model->skeleton();
    BOOST_REQUIRE_EQUAL(skeleton.constraints.size(), 8U);
    v3d::animation::Solved rest;
    rest.start(skeleton, v3d::animation::rest(skeleton));
    const std::uint16_t hand = jointNamed(skeleton, "hand");

    const Mapping::Settings& nod = settingsOf<Mapping>(skeleton, 4);
    BOOST_TEST(nod.source == hand);
    BOOST_TEST(nod.joint == jointNamed(skeleton, "jaw"));
    BOOST_TEST((nod.from == Mapping::Property::RotationX));
    BOOST_TEST((nod.to == Mapping::Property::ScaleZ));
    BOOST_TEST((nod.sourceSpace == Space::World));
    BOOST_TEST((nod.jointSpace == Space::Local));
    BOOST_TEST(nod.inputStart == 1.0F);
    BOOST_TEST(nod.inputEnd == 2.0F);
    BOOST_TEST(nod.outputStart == 3.0F);
    BOOST_TEST(nod.outputEnd == 4.0F);
    BOOST_TEST(nod.add);
    BOOST_TEST(!nod.clamp);
    BOOST_TEST(!nod.on);
    BOOST_TEST(glm::angle(nod.sourceRest * glm::inverse(Transform::placeOf(rest, hand, Space::World).rotation)) < 1e-3F);

    const Slider::Settings& blink = settingsOf<Slider>(skeleton, 5);
    BOOST_REQUIRE(blink.clip != nullptr);
    BOOST_TEST(blink.clip->name == "play");
    BOOST_TEST(blink.clip->channels.size() == model->clips()[0].channels.size());
    BOOST_REQUIRE(blink.source.has_value());
    const Slider::Source source = blink.source.value_or(Slider::Source{});
    BOOST_TEST((source.property == Mapping::Property::TranslationY));
    BOOST_TEST(source.joint == hand);
    BOOST_TEST(blink.reference == 0.5F);
    BOOST_TEST(blink.time == 0.25F);
    BOOST_TEST(blink.timeStart == 0.1F);
    BOOST_TEST(blink.timeEnd.value_or(0.0F) == 0.9F);
    BOOST_TEST(blink.loop);
    BOOST_TEST(!blink.add);
    BOOST_TEST(blink.weight == 0.5F);

    const Transform::Settings& held = settingsOf<Transform>(skeleton, 6);
    BOOST_TEST((held.from == Space::Local));
    BOOST_TEST((held.to == Space::Local));
    BOOST_TEST(close(held.translation, glm::vec3(0.0F, 1.0F, 0.5F)));
    BOOST_TEST(held.rotation == 0.5F);
    BOOST_TEST(close(held.scale, glm::vec3(0.0F)));
    BOOST_TEST(close(held.offset.translation, glm::vec3(1.0F, 2.0F, 3.0F)));
    BOOST_TEST(held.offset.rotation.x == 1.0F);
    BOOST_TEST(held.offset.rotation.w == 0.0F);
    BOOST_TEST(close(held.offset.scale, glm::vec3(2.0F)));
    BOOST_TEST(held.add);
    BOOST_TEST(close(held.rest.translation, Transform::placeOf(rest, hand, Space::Local).translation));

    const Mapping::Settings& bare = settingsOf<Mapping>(skeleton, 7);
    BOOST_TEST((bare.from == Mapping::Property::TranslationX));
    BOOST_TEST(bare.weight == 1.0F);
    BOOST_TEST(bare.inputEnd == 1.0F);
    BOOST_TEST(bare.on);
    BOOST_TEST(bare.clamp);
}

/**
 * A chain of joints is read with its pole, its tip and its softness, and a clip keys the softness.
 * One joint is read with the side that faces its pole.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_chain_and_side_test) {
    const auto model = changed([](json::object& document) {
        const std::string heel = std::to_string(nodeNamed(document, "heel"));
        const std::string knee = std::to_string(nodeNamed(document, "knee"));
        const std::string links = std::to_string(nodeNamed(document, "tail.0")) + "," + std::to_string(nodeNamed(document, "tail.1")) + "," +
            std::to_string(nodeNamed(document, "tail.2"));
        add(document, R"({"type":"chainIk","name":"trunk","joints":[)" + links + R"(],"target":)" + heel + R"(,"pole":)" + knee +
            R"(,"tip":[0,0.5,0],"softness":0.25,"weight":0.5,"on":false})");
        add(document, R"({"type":"ik","name":"look","joints":[)" + std::to_string(nodeNamed(document, "jaw")) + R"(],"target":)" + heel + R"(,"pole":)" + knee +
            R"(,"tip":[0,1,0],"side":[0,0,2]})");
        // the sword's weight has one number at each key
        for (const json::value& channel : animationOf(document, 0)["channels"].as_array()) {
            if (channel.at("target").at("path").as_string() == "pointer") {
                keyWith(document, "4/softness", channel.at("sampler").to_number<std::int64_t>());
                break;
            }
        }
    });
    const Skeleton& skeleton = model->skeleton();
    BOOST_REQUIRE_EQUAL(skeleton.constraints.size(), 6U);
    const ChainIk::Settings& trunk = settingsOf<ChainIk>(skeleton, 4);
    BOOST_TEST(trunk.name == "trunk");
    BOOST_TEST((trunk.joints == std::vector<std::uint16_t>{ jointNamed(skeleton, "tail.0"), jointNamed(skeleton, "tail.1"), jointNamed(skeleton, "tail.2") }));
    BOOST_TEST(trunk.target == jointNamed(skeleton, "heel"));
    BOOST_TEST((trunk.pole == jointNamed(skeleton, "knee")));
    BOOST_TEST(close(trunk.tip, glm::vec3(0.0F, 0.5F, 0.0F)));
    BOOST_TEST(trunk.softness == 0.25F);
    BOOST_TEST(trunk.weight == 0.5F);
    BOOST_TEST(!trunk.on);
    const Ik::Settings& look = settingsOf<Ik>(skeleton, 5);
    BOOST_TEST((look.pole == jointNamed(skeleton, "knee")));
    BOOST_REQUIRE(look.side.has_value());
    BOOST_TEST(close(look.side.value_or(glm::vec3(0.0F)), glm::vec3(0.0F, 0.0F, 2.0F)));
    BOOST_TEST(!settingsOf<Ik>(skeleton, LEG).side.has_value());
    const Keys& keys = model->clips()[0].constraints;
    BOOST_REQUIRE_EQUAL(keys.numbers.size(), 2U);
    BOOST_TEST(keys.numbers[1].constraint == 4U);
    BOOST_TEST(keys.numbers[1].index == ChainIk::SOFTNESS);
}

/** A chain that is broken refuses the file, and the reason names it. **/
BOOST_AUTO_TEST_CASE(gltf_constraints_chain_refused_test) {
    const auto chained = [](const std::string& says, const std::vector<std::string>& joints, const std::string& target, bool tipped = true) {
        refused<kind::Model>(CONSTRAINED, says, [&](json::object& document) {
            json::array links;
            for (const std::string& joint : joints) {
                links.emplace_back(nodeNamed(document, joint));
            }
            json::object made{ { "type", "chainIk" }, { "name", "trunk" }, { "joints", links }, { "target", nodeNamed(document, target) } };
            if (tipped) {
                made["tip"] = json::array{ 0, 1, 0 };
            }
            constraintsOf(document).push_back(made);
        });
    };
    chained("does not stand below the one before it", { "tail.0", "jaw" }, "heel");
    chained("does not stand below the one before it", { "tail.1", "tail.0" }, "heel");
    chained("target moves with a joint it poses", { "tail.0", "tail.1" }, "tail.1");
    chained("no tip", { "tail.0", "tail.1" }, "heel", false);
}

/**
 * A field of several numbers is keyed as one and read as a track for each. The clip is as long as
 * the last of a constraint's keys and resets.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_keys_test) {
    const auto model = changed([](json::object& document) {
        // the hand's translation has two keys or more, each three numbers
        keyWith(document, "1/offsetTranslation", samplerOf(document, "hand", "translation"));
        extensionOf(animationOf(document, 0))["resets"] = json::parse(R"([{"time":0.25},{"time":2.5,"constraint":3}])");
    });
    const Clip& clip = model->clips()[0];
    BOOST_REQUIRE_EQUAL(clip.constraints.numbers.size(), 4U);
    for (std::size_t axis = 0; axis < 3; axis++) {
        const auto& track = clip.constraints.numbers[axis + 1];
        BOOST_TEST(track.constraint == SWORD);
        BOOST_TEST(track.index == Transform::OFFSET_TRANSLATION + axis);
        BOOST_TEST(track.times.size() == track.values.size());
    }
    BOOST_REQUIRE_EQUAL(clip.constraints.resets.size(), 2U);
    BOOST_TEST(!clip.constraints.resets[0].constraint.has_value());
    BOOST_TEST(clip.duration == 2.5F);
}

/**
 * A constraint, a key or a reset that is broken refuses the file, and the reason names it.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_refused_test) {
    const auto refusedWith = [](const std::string& says, std::size_t index, const std::string& field, const json::value& value) {
        BOOST_TEST_CONTEXT(field) {
            refused<kind::Model>(CONSTRAINED, says, [&](json::object& document) { constraintAt(document, index)[field] = value; });
        }
    };
    refusedWith("which a skeleton does not hold", LEG, "type", "hinge");
    refusedWith("the constraint 'leg' at index 0", LEG, "target", 999);
    refusedWith("target names a node that is not a joint", LEG, "target", "heel");
    refusedWith("weight is not a number", LEG, "weight", "all");
    refusedWith("on is not true or false", LEG, "on", 1);
    refusedWith("tip is not 3 numbers", LEG, "tip", json::array{ 0, 1 });
    refusedWith("jointSpace is 'parent'", SWORD, "jointSpace", "parent");
    refusedWith("vertices is not the index of an accessor", TAIL, "vertices", 999);
    refusedWith("vertices is not a whole number", TAIL, "vertices", 0.5);
    refusedWith("axis has no direction", TAIL, "axis", json::array{ 0, 0, 0 });
    refusedWith("turn is 'twist'", TAIL, "turn", "twist");
    const auto changedTo = [](const std::string& says, const fixtures::Change& change) { refused<kind::Model>(CONSTRAINED, says, change); };
    changedTo("no tip", [](json::object& document) { constraintAt(document, LEG).erase("tip"); });
    changedTo("no tip", [](json::object& document) { constraintAt(document, EAR).erase("tip"); });
    changedTo("has no target", [](json::object& document) { constraintAt(document, LEG).erase("target"); });
    changedTo("has no list of joints", [](json::object& document) { constraintAt(document, LEG).erase("joints"); });
    changedTo("does not stand below its first", [](json::object& document) {
        constraintAt(document, LEG)["joints"] = json::array{ nodeNamed(document, "shin"), nodeNamed(document, "thigh") };
    });
    changedTo("more than the two", [](json::object& document) {
        constraintAt(document, LEG)["joints"] = json::array{ nodeNamed(document, "root"), nodeNamed(document, "thigh"), nodeNamed(document, "shin") };
    });
    changedTo("target moves with a joint it poses", [](json::object& document) { constraintAt(document, LEG)["target"] = nodeNamed(document, "shin"); });
    changedTo("pole moves with a joint it poses", [](json::object& document) { constraintAt(document, LEG)["pole"] = nodeNamed(document, "thigh"); });
    changedTo("list one before a joint above it", [](json::object& document) {
        constraintAt(document, TAIL)["joints"] = json::array{ nodeNamed(document, "tail.1"), nodeNamed(document, "tail.0") };
    });
    changedTo("target moves with a joint it poses", [](json::object& document) { constraintAt(document, TAIL)["target"] = nodeNamed(document, "tail.1"); });
    // the mesh is no joint
    changedTo("target names a node that is not a joint", [](json::object& document) { constraintAt(document, LEG)["target"] = nodeNamed(document, "Skin"); });
    changedTo("animation is not the index of an animation", [](json::object& document) { add(document, R"({"type":"slider","animation":4})"); });
    changedTo("its constraints are not an array", [](json::object& document) { extensionOf(document)["constraints"] = "none"; });

    // keys and resets
    const auto keyedTo = [&changedTo](const std::string& says, const std::string& pointer) {
        changedTo(says, [&pointer](json::object& document) { keyWith(document, pointer, samplerOf(document, "hand", "translation")); });
    };
    keyedTo("the animation 'play': the keys of /extensions/V3D_rig/constraints/9/weight", "9/weight");
    keyedTo("nothing a constraint of the type transform can have keyed", "1/softness");
    keyedTo("are not 1 numbers each", "0/weight");
    keyedTo("/extensions/V3D_rig/constraints/0", "0");
    const auto resetTo = [&changedTo](const std::string& says, const std::string& resets) {
        changedTo(says, [&resets](json::object& document) { extensionOf(animationOf(document, 0))["resets"] = json::parse(resets); });
    };
    resetTo("not of the type physics", R"([{"time":0.5,"constraint":0}])");
    resetTo("not of the type physics", R"([{"time":0.5,"constraint":9}])");
    resetTo("comes before the one before it", R"([{"time":0.5},{"time":0.25}])");
    resetTo("has no time", R"([{"constraint":3}])");
}

/**
 * A model with constraints and no skeleton is refused, since they have nothing to pose.
 **/
BOOST_AUTO_TEST_CASE(gltf_constraints_without_a_skeleton_test) {
    refused<kind::Model>("rigs/figure.glb", "no skeleton", [](json::object& document) {
        extensionOf(document)["constraints"] = json::parse(R"([{"type":"physics","joint":0,"tip":[0,1,0]}])");
        for (json::value& node : document["nodes"].as_array()) {
            node.as_object().erase("skin");
        }
        document.erase("skins");
    });
    // a key of a constraint the file lacks is broken with no clip to hold it, too
    refused<kind::Model>("rigs/figure.glb", "a constraint the file does not hold", [](json::object& document) {
        for (json::value& node : document["nodes"].as_array()) {
            node.as_object().erase("skin");
        }
        document.erase("skins");
        keyWith(document, "0/weight", 0);
    });
}

};  // namespace
