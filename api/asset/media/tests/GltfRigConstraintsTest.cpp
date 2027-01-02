/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LoadedGlb.h"

#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/constraint/ChainIk.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/asset/media/kind/Rig.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace json = boost::json;
namespace rig = v3d::animation::rig;
using fixtures::animationOf;
using fixtures::extensionOf;
using fixtures::loadChanged;
using fixtures::refused;
using v3d::animation::constraint::Layout;
using v3d::animation::constraint::Space;
using RigAsset = v3d::asset::media::kind::Rig;

// a root at node 7 with a, node 5, on it and b, node 3, on a. Its slot 9 shows a path, and its clip
// pulse is a second long - api/asset/tests/generators/make_rig_fixtures.py, run in Blender
const char* const EFFECTS = "rigs/effects.glb";

// one of each kind, in an order that puts the slider last
const char* const EVERY_KIND = R"([
    {"type":"ik","name":"reach","joints":[3],"target":5,"length":2.5,"softness":0.25,"bend":false,"compress":true,"stretch":true,"uniform":true},
    {"type":"transform","name":"held","joints":[3],"target":5,"targetSpace":"local","jointSpace":"local","translation":[0.5,0.25],
     "rotation":0.75,"scale":[0,1],"shear":0.5,"offsetTranslation":[1,2],"offsetRotation":0.5,"offsetScale":[2,3],"offsetShear":[0.1,0.2],"add":true},
    {"type":"mapping","name":"turned","source":3,"sourceProperty":"rotation","sourceSpace":"world","joint":5,"jointProperty":"shearY","outputEnd":0.5},
    {"type":"path","name":"rail","joints":[5,3],"slot":9,"positionMeasure":"length","spacingMeasure":"fraction","turn":"chain","position":0.5,
     "spacing":0.25,"translation":[1,0],"rotation":0.5,"offset":0.125},
    {"type":"physics","name":"sway","joint":3,"inertia":0.5,"strength":50,"damping":3,"mass":2,"wind":1,"gravity":4,"limit":100,
     "translation":[1,0.5],"rotation":0.25,"scale":0.75,"shear":0.5,"weight":0.5,"on":false},
    {"type":"slider","name":"breathe","animation":0,"source":5,"sourceProperty":"scaleX","sourceSpace":"world","reference":1,"time":0.5,"add":true}
])";

constexpr std::size_t REACH = 0;
constexpr std::size_t PATH = 3;
constexpr std::size_t SWAY = 4;
constexpr std::size_t BREATHE = 5;

json::object& rigOf(json::object& document) {
    return extensionOf(document)["rigs"].as_array()[0].as_object();
}

/** Give the fixture's rig every kind of constraint. **/
void constrain(json::object& document) {
    rigOf(document)["constraints"] = json::parse(EVERY_KIND);
}

boost::shared_ptr<RigAsset> changed(const fixtures::Change& change) {
    const auto asset = loadChanged<RigAsset>(EFFECTS, change);
    BOOST_REQUIRE_MESSAGE(asset.has_value(), (asset.has_value() ? std::string() : asset.error().reason));
    return *asset;
}

/** One of a rig's constraints, as the kind it should be. **/
template <typename T>
const T::Settings& settingsOf(const rig::Rig& held, std::size_t index) {
    BOOST_REQUIRE(index < held.constraints.size());
    const T* found = dynamic_cast<const T*>(held.constraints[index].get());
    BOOST_REQUIRE_MESSAGE(found != nullptr, "constraint " << index << " is of another kind");
    return found->settings();
}

/** The sampler of the channel whose path, or whose pointer's end, is the one given. **/
std::int64_t samplerOf(json::object& document, const std::string& path) {
    for (const json::value& channel : animationOf(document, 0)["channels"].as_array()) {
        const json::object& target = channel.at("target").as_object();
        bool found = target.at("path").as_string() == path;
        if (!found && target.contains("extensions")) {
            const json::string& at = target.at("extensions").at("KHR_animation_pointer").at("pointer").as_string();
            found = std::string(at).ends_with(path);
        }
        if (found) {
            return channel.at("sampler").to_number<std::int64_t>();
        }
    }
    BOOST_FAIL("nothing keys " << path);
    return 0;
}

/** Key what a pointer into V3D_rig names with the keys of another channel of the clip. **/
void keyWith(json::object& document, const std::string& pointer, std::int64_t sampler) {
    const json::object target{ { "path", "pointer" }, { "extensions", { { "KHR_animation_pointer", { { "pointer", "/extensions/V3D_rig/" + pointer } } } } } };
    animationOf(document, 0)["channels"].as_array().push_back(json::object{ { "sampler", sampler }, { "target", target } });
}

/**
 * Every kind of constraint is read into a rig, with its fields.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_every_kind_test) {
    const auto asset = changed(&constrain);
    const rig::Rig& held = *asset->figures()[0].rig;
    BOOST_REQUIRE_EQUAL(held.constraints.size(), 6U);

    const auto& reach = settingsOf<rig::constraint::Ik>(held, REACH);
    BOOST_TEST(reach.name == "reach");
    BOOST_TEST(reach.first == 2U);
    BOOST_TEST(!reach.second.has_value());
    BOOST_TEST(reach.target == 1U);
    BOOST_TEST(reach.length == 2.5F);
    BOOST_TEST(reach.softness == 0.25F);
    BOOST_TEST(!reach.bend);
    BOOST_TEST(reach.compress);
    BOOST_TEST(reach.stretch);
    BOOST_TEST(reach.uniform);

    const auto& follow = settingsOf<rig::constraint::Transform>(held, 1);
    BOOST_TEST(follow.joints == std::vector<std::uint16_t>{ 2 });
    BOOST_TEST(follow.target == 1U);
    BOOST_TEST((follow.from == Space::Local));
    BOOST_TEST((follow.to == Space::Local));
    BOOST_TEST((follow.translation == glm::vec2(0.5F, 0.25F)));
    BOOST_TEST(follow.rotation == 0.75F);
    BOOST_TEST((follow.scale == glm::vec2(0.0F, 1.0F)));
    BOOST_TEST(follow.shear == 0.5F);
    BOOST_TEST((follow.offset.translation == glm::vec2(1.0F, 2.0F)));
    BOOST_TEST(follow.offset.rotation == 0.5F);
    BOOST_TEST((follow.offset.scale == glm::vec2(2.0F, 3.0F)));
    BOOST_TEST((follow.offset.shear == glm::vec2(0.1F, 0.2F)));
    BOOST_TEST(follow.add);

    const auto& turned = settingsOf<rig::constraint::Mapping>(held, 2);
    BOOST_TEST((turned.from == rig::constraint::Mapping::Property::Rotation));
    BOOST_TEST((turned.to == rig::constraint::Mapping::Property::ShearY));
    BOOST_TEST((turned.sourceSpace == Space::World));
    BOOST_TEST((turned.jointSpace == Space::Local));
    BOOST_TEST(turned.outputEnd == 0.5F);

    const auto& rail = settingsOf<rig::constraint::Path>(held, PATH);
    BOOST_TEST((rail.joints == std::vector<std::uint16_t>{ 1, 2 }));
    BOOST_TEST(rail.slot == 9U);
    BOOST_TEST((rail.layout.position == Layout::Measure::Length));
    BOOST_TEST((rail.layout.spacing == Layout::Measure::Fraction));
    BOOST_TEST((rail.layout.turn == Layout::Turn::Chain));
    BOOST_TEST(rail.position == 0.5F);
    BOOST_TEST(rail.spacing == 0.25F);
    BOOST_TEST((rail.translation == glm::vec2(1.0F, 0.0F)));
    BOOST_TEST(rail.rotation == 0.5F);
    BOOST_TEST(rail.offset == 0.125F);

    const auto& sway = settingsOf<rig::constraint::Physics>(held, SWAY);
    BOOST_TEST(sway.joint == 2U);
    BOOST_TEST(sway.tuning.inertia == 0.5F);
    BOOST_TEST(sway.tuning.strength == 50.0F);
    BOOST_TEST(sway.tuning.damping == 3.0F);
    BOOST_TEST(sway.tuning.mass == 2.0F);
    BOOST_TEST(sway.tuning.wind == 1.0F);
    BOOST_TEST(sway.tuning.gravity == 4.0F);
    BOOST_TEST(sway.tuning.limit == 100.0F);
    BOOST_TEST((sway.translation == glm::vec2(1.0F, 0.5F)));
    BOOST_TEST(sway.rotation == 0.25F);
    BOOST_TEST(sway.scale == 0.75F);
    BOOST_TEST(sway.shear == 0.5F);
    BOOST_TEST(sway.weight == 0.5F);
    BOOST_TEST(!sway.on);

    const auto& breathe = settingsOf<rig::constraint::Slider>(held, BREATHE);
    BOOST_REQUIRE(breathe.clip != nullptr);
    BOOST_TEST(breathe.clip->name == "pulse");
    BOOST_REQUIRE(breathe.source.has_value());
    const auto source = breathe.source.value_or(rig::constraint::Slider::Source{});
    BOOST_TEST(source.joint == 1U);
    BOOST_TEST((source.property == rig::constraint::Mapping::Property::ScaleX));
    BOOST_TEST((source.space == Space::World));
    BOOST_TEST(breathe.reference == 1.0F);
    BOOST_TEST(breathe.time == 0.5F);
    BOOST_TEST(!breathe.timeEnd.has_value());
    BOOST_TEST(breathe.add);
}

/**
 * A field left out is what the constraint's settings have, and a chain is as long as its last
 * joint.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_defaults_test) {
    const auto asset = changed([](json::object& document) {
        extensionOf(document["nodes"].as_array()[3].as_object())["length"] = 1.5;
        rigOf(document)["constraints"] = json::parse(R"([{"type":"ik","joints":[3],"target":5},{"type":"physics","joint":3},
            {"type":"transform","joints":[3],"target":5}])");
    });
    const rig::Rig& held = *asset->figures()[0].rig;
    const auto& reach = settingsOf<rig::constraint::Ik>(held, 0);
    BOOST_TEST(reach.length == 1.5F);
    BOOST_TEST(reach.bend);
    BOOST_TEST(reach.weight == 1.0F);
    BOOST_TEST(reach.on);
    const auto& sway = settingsOf<rig::constraint::Physics>(held, 1);
    BOOST_TEST(sway.tuning.limit == rig::constraint::Physics::Settings{}.tuning.limit);
    BOOST_TEST(sway.rotation == 1.0F);
    BOOST_TEST((sway.translation == glm::vec2(0.0F)));
    const auto& follow = settingsOf<rig::constraint::Transform>(held, 2);
    BOOST_TEST((follow.from == Space::World));
    BOOST_TEST((follow.translation == glm::vec2(1.0F)));
    BOOST_TEST(!follow.add);
}

/**
 * A chain of a rig is read with its length, which is its last joint's when the file gives none.
 * One that lists a joint which does not stand below the one before it is refused.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_chain_test) {
    const auto asset = changed([](json::object& document) {
        extensionOf(document["nodes"].as_array()[3].as_object())["length"] = 1.5;
        rigOf(document)["constraints"] = json::parse(R"([{"type":"chainIk","name":"trunk","joints":[3],"target":5,"length":2,"softness":0.25},
            {"type":"chainIk","joints":[3],"target":5}])");
    });
    const rig::Rig& held = *asset->figures()[0].rig;
    const auto& trunk = settingsOf<rig::constraint::ChainIk>(held, 0);
    BOOST_TEST(trunk.name == "trunk");
    BOOST_TEST(trunk.joints == std::vector<std::uint16_t>{ 2 });
    BOOST_TEST(trunk.target == 1U);
    BOOST_TEST(trunk.length == 2.0F);
    BOOST_TEST(trunk.softness == 0.25F);
    BOOST_TEST(settingsOf<rig::constraint::ChainIk>(held, 1).length == 1.5F);
    refused<RigAsset>(EFFECTS, "does not stand below the one before it", [](json::object& document) {
        rigOf(document)["constraints"] = json::parse(R"([{"type":"chainIk","joints":[3,5],"target":7}])");
    });
}

/**
 * A skin holds the constraints it lists.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_skin_test) {
    const auto asset = changed([](json::object& document) {
        constrain(document);
        rigOf(document)["skins"].as_array()[1].as_object()["constraints"] = json::array{ 0, 4 };
    });
    const rig::Rig& held = *asset->figures()[0].rig;
    BOOST_TEST(held.skins[0].constraints.empty());
    BOOST_TEST((held.skins[1].constraints == std::vector<std::uint16_t>{ 0, 4 }));
}

/**
 * A clip keys a rig's constraints and resets its springs, and lasts until the last of them.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_keys_test) {
    const auto asset = changed([](json::object& document) {
        constrain(document);
        keyWith(document, "rigs/0/constraints/1/offsetShear", samplerOf(document, "/shear"));
        // the joint's inheritance is keyed in steps of whole numbers, as a switch is
        keyWith(document, "rigs/0/constraints/1/add", samplerOf(document, "/inherit"));
        extensionOf(animationOf(document, 0))["rigs"] = json::parse(R"([{"resets":[{"time":0.5},{"time":3,"constraint":4}]}])");
    });
    const rig::Clip& clip = asset->figures()[0].clips[0];
    BOOST_REQUIRE_EQUAL(clip.constraints.numbers.size(), 2U);
    for (std::size_t axis = 0; axis < 2; axis++) {
        const auto& track = clip.constraints.numbers[axis];
        BOOST_TEST(track.constraint == 1U);
        BOOST_TEST(track.index == rig::constraint::Transform::OFFSET_SHEAR + axis);
        BOOST_TEST(!track.times.empty());
        BOOST_TEST(track.times.size() == track.values.size());
    }
    BOOST_REQUIRE_EQUAL(clip.constraints.switches.size(), 1U);
    const auto& add = clip.constraints.switches[0];
    BOOST_TEST(add.constraint == 1U);
    BOOST_TEST(add.index == rig::constraint::Transform::ADD);
    BOOST_TEST(!add.times.empty());
    BOOST_TEST(add.times.size() == add.values.size());
    BOOST_TEST(std::ranges::count(add.values, true) > 0);
    BOOST_REQUIRE_EQUAL(clip.constraints.resets.size(), 2U);
    BOOST_TEST(!clip.constraints.resets[0].constraint.has_value());
    BOOST_TEST(clip.constraints.resets[1].constraint.value_or(0) == SWAY);
    BOOST_TEST(clip.duration == 3.0F);
    // a slider's clip is the clip, its constraints' keys included
    const auto& breathe = settingsOf<rig::constraint::Slider>(*asset->figures()[0].rig, BREATHE);
    BOOST_REQUIRE(breathe.clip != nullptr);
    BOOST_TEST(breathe.clip->constraints.numbers.size() == 2U);
}

/**
 * Keys of a model's constraints are the model's, and a rig in the same file reads without them.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_of_a_model_test) {
    const auto asset = changed([](json::object& document) { keyWith(document, "constraints/0/weight", samplerOf(document, "rotation")); });
    BOOST_TEST(asset->figures()[0].rig->constraints.empty());
    BOOST_TEST(asset->figures()[0].clips[0].constraints.numbers.empty());
}

/**
 * A broken constraint, key, reset or skin refuses the file, and the reason names it.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_constraints_refused_test) {
    const auto changedTo = [](const std::string& says, const fixtures::Change& change) {
        refused<RigAsset>(EFFECTS, says, [&change](json::object& document) {
            constrain(document);
            change(document);
        });
    };
    const auto with = [&changedTo](const std::string& says, std::size_t index, const std::string& field, const json::value& value) {
        BOOST_TEST_CONTEXT(field) {
            changedTo(says, [&](json::object& document) { rigOf(document)["constraints"].as_array()[index].as_object()[field] = value; });
        }
    };
    with("the rig 'effects': the constraint 'reach' at index 0", REACH, "target", 40);
    with("which a rig does not hold", REACH, "type", "hinge");
    with("second joint does not stand below its first", REACH, "joints", json::array{ 3, 5 });
    with("softness", REACH, "softness", "soft");
    with("target", 1, "target", 3);
    with("sourceProperty", 2, "sourceProperty", "rotationX");
    with("slot", PATH, "slot", 90);
    with("no path to show", PATH, "slot", 0);
    with("list one before a joint above it", PATH, "joints", json::array{ 3, 5 });
    with("translation", SWAY, "translation", json::array{ 1, 1, 1 });
    with("animation", BREATHE, "animation", 7);

    changedTo("owns a constraint", [](json::object& document) { rigOf(document)["skins"].as_array()[0].as_object()["constraints"] = json::array{ 6 }; });
    changedTo("not an array", [](json::object& document) { rigOf(document)["skins"].as_array()[0].as_object()["constraints"] = 1; });
    changedTo("keys nothing of the rig", [](json::object& document) {
        document["animations"].as_array().push_back(json::object{ { "name", "still" }, { "channels", json::array() }, { "samplers", json::array() } });
        rigOf(document)["constraints"].as_array()[BREATHE].as_object()["animation"] = 1;
    });
    changedTo("/extensions/V3D_rig/rigs/0/constraints/8/weight", [](json::object& document) { keyWith(document, "rigs/0/constraints/8/weight", samplerOf(document, "/shear")); });
    changedTo("/extensions/V3D_rig/rigs/0/constraints/0/tip", [](json::object& document) { keyWith(document, "rigs/0/constraints/0/tip", samplerOf(document, "/shear")); });
    changedTo("/extensions/V3D_rig/rigs/0/constraints/0", [](json::object& document) { keyWith(document, "rigs/0/constraints/0", samplerOf(document, "/shear")); });
    changedTo("reset", [](json::object& document) {
        extensionOf(animationOf(document, 0))["rigs"] = json::parse(R"([{"resets":[{"time":0.5,"constraint":0}]}])");
    });
}

};  // namespace
