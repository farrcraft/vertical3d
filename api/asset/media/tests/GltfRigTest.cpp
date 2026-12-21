/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/asset/Manager.h>
#include <api/asset/media/Loaders.h>
#include <api/asset/media/kind/Model.h>
#include <api/asset/media/kind/Rig.h>
#include <api/log/Logger.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <ios>
#include <iterator>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace rig = v3d::animation::rig;

// a body, a head and two two-bone arms, with a sleeve weighted across the elbow and a hand of two
// attachments. It has a second skin, and a clip that swaps the hand, passes the far arm behind
// the body and keys a colour - api/asset/tests/generators/make_rig_fixtures.py, run in Blender
const char* const FIGURE = "rigs/figure.glb";

// every blend mode, a dark colour, a deform target, a linked mesh, a sequence, a clipping
// polygon, a bounding box, a point and a path, and a keyed shear and inheritance - the same script
const char* const EFFECTS = "rigs/effects.glb";

// how far a position read may be from where the script put it
constexpr float NEAR = 1e-4F;

constexpr float DEGREE = std::numbers::pi_v<float> / 180.0F;

boost::shared_ptr<v3d::log::Logger> logger() {
    return boost::make_shared<v3d::log::Logger>();
}

v3d::asset::Manager manager(const std::string& root) {
    v3d::asset::Manager made(root, logger());
    v3d::asset::media::registerLoaders(made, logger());
    return made;
}

boost::shared_ptr<v3d::asset::media::kind::Rig> load(const char* name) {
    v3d::asset::Manager assets = manager("data");
    auto loaded = assets.load<v3d::asset::media::kind::Rig>(name);
    BOOST_REQUIRE_MESSAGE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    return *loaded;
}

/**
 * A fixture with its JSON changed, written beside the others in a directory of its own, and
 * loaded as a rig.
 *
 * @return why the load was refused, or nothing when it loaded
 **/
std::optional<std::string> refusal(const char* name, const std::function<void(boost::json::object&)>& change) {
    boost::filesystem::ifstream in(boost::filesystem::path("data") / name, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    BOOST_REQUIRE(bytes.size() > 20);

    // a .glb is a header of twelve bytes, a chunk of JSON, and a chunk of binary
    std::uint32_t length = 0;
    std::memcpy(&length, bytes.data() + 12, sizeof(length));
    boost::json::value document = boost::json::parse(std::string(bytes.data() + 20, length));
    change(document.as_object());
    std::string json = boost::json::serialize(document);
    json.resize((json.size() + 3) / 4 * 4, ' ');

    std::vector<char> written(bytes.begin(), bytes.begin() + 12);
    const auto put = [&written](std::uint32_t value) {
        const char* at = reinterpret_cast<const char*>(&value);
        written.insert(written.end(), at, at + sizeof(value));
    };
    put(static_cast<std::uint32_t>(json.size()));
    written.insert(written.end(), bytes.begin() + 16, bytes.begin() + 20);
    written.insert(written.end(), json.begin(), json.end());
    written.insert(written.end(), bytes.begin() + 20 + length, bytes.end());
    const auto total = static_cast<std::uint32_t>(written.size());
    std::memcpy(written.data() + 8, &total, sizeof(total));

    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_gltf_rig";
    boost::filesystem::create_directories(directory);
    {
        boost::filesystem::ofstream out(directory / "changed.glb", std::ios::binary | std::ios::trunc);
        out.write(written.data(), static_cast<std::streamsize>(written.size()));
    }
    v3d::asset::Manager assets = manager(directory.string());
    const auto loaded = assets.load<v3d::asset::media::kind::Rig>("changed.glb");
    boost::filesystem::remove_all(directory);
    if (loaded) {
        return std::nullopt;
    }
    return loaded.error().reason;
}

/**
 * Whether a refusal was made, and says what it should.
 **/
void refused(const std::optional<std::string>& reason, const std::string& says) {
    BOOST_REQUIRE_MESSAGE(reason.has_value(), "the file loaded, and should have been refused for: " + says);
    const std::string said = reason.value_or(std::string());
    BOOST_TEST_MESSAGE(said);
    BOOST_TEST(said.find(says) != std::string::npos, "the refusal \"" << said << "\" does not say \"" << says << "\"");
}

boost::json::object& rigOf(boost::json::object& document) {
    return document["extensions"].as_object()["V3D_rig"].as_object()["rigs"].as_array()[0].as_object();
}

std::size_t jointNamed(const rig::Rig& rig, const std::string& name) {
    const auto found = std::find_if(rig.joints.begin(), rig.joints.end(), [&name](const rig::Joint& joint) { return joint.name == name; });
    BOOST_REQUIRE(found != rig.joints.end());
    return static_cast<std::size_t>(found - rig.joints.begin());
}

std::size_t slotNamed(const rig::Rig& rig, const std::string& name) {
    const auto found = std::find_if(rig.slots.begin(), rig.slots.end(), [&name](const rig::Slot& slot) { return slot.name == name; });
    BOOST_REQUIRE(found != rig.slots.end());
    return static_cast<std::size_t>(found - rig.slots.begin());
}

/**
 * The attachment a slot has under a name in a skin.
 **/
std::uint32_t attachmentOf(const rig::Rig& rig, const std::string& slot, std::size_t skin, const std::string& name) {
    const std::size_t index = slotNamed(rig, slot);
    const std::vector<std::string>& names = rig.slots[index].names;
    const auto named = std::find(names.begin(), names.end(), name);
    BOOST_REQUIRE(named != names.end());
    const auto found = rig.skins[skin].attachments.find({ static_cast<std::uint16_t>(index), static_cast<std::uint16_t>(named - names.begin()) });
    BOOST_REQUIRE(found != rig.skins[skin].attachments.end());
    return found->second;
}

/**
 * The part a slot draws, as a pose and a skin draw it.
 **/
rig::Part partOf(const rig::Rig& rig, const rig::Pose& pose, std::size_t skin, const std::string& slot) {
    std::vector<rig::Part> parts;
    rig::parts(rig, pose, skin, &parts);
    const std::size_t index = slotNamed(rig, slot);
    const auto found = std::find_if(parts.begin(), parts.end(), [index](const rig::Part& part) {
        return part.slot == index && (part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh);
    });
    BOOST_REQUIRE(found != parts.end());
    return *found;
}

rig::Pose at(const rig::Rig& rig, const rig::Clip& clip, float time) {
    rig::Pose pose = rig::rest(rig);
    rig::sample(rig, clip, time, &pose);
    return pose;
}

glm::vec2 centreOf(const rig::Part& part) {
    glm::vec2 sum(0.0F);
    for (const glm::vec2& position : part.positions) {
        sum += position;
    }
    return sum / static_cast<float>(part.positions.size());
}

glm::vec2 turned(glm::vec2 point, glm::vec2 about, float angle) {
    const glm::vec2 from = point - about;
    return about + glm::vec2((from.x * std::cos(angle)) - (from.y * std::sin(angle)), (from.x * std::sin(angle)) + (from.y * std::cos(angle)));
}

void near(glm::vec2 found, glm::vec2 expected, const std::string& what) {
    BOOST_TEST(glm::distance(found, expected) < NEAR, what << " is at " << found.x << ", " << found.y << " rather than " << expected.x << ", " << expected.y);
}

/**
 * Whether two sets of points are the same, in any order.
 **/
void sameAs(const std::vector<glm::vec2>& found, const std::vector<glm::vec2>& expected, const std::string& what) {
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (const glm::vec2& point : expected) {
        const bool there = std::any_of(found.begin(), found.end(), [&point](const glm::vec2& at) { return glm::distance(at, point) < NEAR; });
        BOOST_TEST(there, what << " has no point at " << point.x << ", " << point.y);
    }
}


/**
 * The figure's joints, slots, skins and images are what the script made. Each joint comes after
 * its parent, and each slot is on its joint and shows its attachment. The second skin gives the
 * body and the head other attachments.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_figure_setup_test) {
    const auto asset = load(FIGURE);
    BOOST_REQUIRE_EQUAL(asset->figures().size(), 1U);
    BOOST_TEST(asset->notes().empty());
    const rig::Rig& figure = *asset->figures()[0].rig;
    BOOST_TEST(figure.name == "figure");

    BOOST_REQUIRE_EQUAL(figure.joints.size(), 7U);
    const std::map<std::string, std::string> parents{ { "root", "" }, { "body", "root" }, { "head", "body" }, { "farUpper", "body" },
        { "farLower", "farUpper" }, { "nearUpper", "body" }, { "nearLower", "nearUpper" } };
    for (std::size_t index = 0; index < figure.joints.size(); index++) {
        const rig::Joint& joint = figure.joints[index];
        BOOST_TEST(joint.parent < static_cast<std::int32_t>(index));
        const std::string parent = joint.parent >= 0 ? figure.joints[joint.parent].name : "";
        BOOST_REQUIRE(parents.contains(joint.name));
        BOOST_TEST(parent == parents.at(joint.name), joint.name << "'s parent is '" << parent << "'");
    }
    BOOST_CHECK_CLOSE(figure.joints[jointNamed(figure, "body")].length, 0.7F, 1e-3F);

    const std::vector<std::string> slots{ "body", "head", "farUpper", "farLower", "sleeve", "hand" };
    BOOST_REQUIRE_EQUAL(figure.slots.size(), slots.size());
    for (std::size_t index = 0; index < slots.size(); index++) {
        BOOST_TEST(figure.slots[index].name == slots[index]);
        BOOST_TEST(figure.slots[index].attachment >= 0);
        BOOST_TEST((figure.slots[index].blend == rig::Slot::Blend::Normal));
        BOOST_TEST(!figure.slots[index].dark.has_value());
    }
    BOOST_TEST(figure.joints[figure.slots[slotNamed(figure, "hand")].joint].name == "nearLower");
    BOOST_TEST(figure.slots[slotNamed(figure, "hand")].names == std::vector<std::string>({ "open", "closed" }), boost::test_tools::per_element());
    BOOST_TEST(figure.slots[slotNamed(figure, "hand")].attachment == 0);

    BOOST_REQUIRE_EQUAL(figure.skins.size(), 2U);
    BOOST_TEST(figure.skins[0].name == "plain");
    BOOST_TEST(figure.skins[0].attachments.size() == 7U);
    BOOST_TEST(figure.skins[1].name == "armour");
    BOOST_TEST(figure.skins[1].attachments.size() == 2U);

    // the atlas is stored in the file, so it arrives decoded under the image's name
    BOOST_TEST(!figure.images.empty());
    for (const rig::Image& image : figure.images) {
        BOOST_TEST(image.texture == "atlas");
    }
    BOOST_REQUIRE(asset->texture("atlas"));
    BOOST_TEST(asset->texture("atlas")->width() == 64U);
}

/**
 * At rest each region stands where the script put it, showing its rectangle of the atlas with
 * the top of the image at the top, and the sleeve's points are where the script put them.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_figure_rest_test) {
    const auto asset = load(FIGURE);
    const rig::Rig& figure = *asset->figures()[0].rig;
    const rig::Pose pose = rig::rest(figure);

    const rig::Part body = partOf(figure, pose, 0, "body");
    sameAs(body.positions, { { -0.2F, 0.775F }, { 0.2F, 0.775F }, { 0.2F, 1.525F }, { -0.2F, 1.525F } }, "the body");
    const rig::Image& image = figure.images[body.image];
    near(image.min, glm::vec2(0.0F, 0.0F), "the body's image's top left");
    near(image.max, glm::vec2(16.0F / 64.0F, 24.0F / 64.0F), "the body's image's bottom right");
    // a region's first corner is its bottom left, which shows the bottom left of its image
    near(body.positions[0], glm::vec2(-0.2F, 0.775F), "the body's first corner");
    near(body.uvs[0], glm::vec2(0.0F, 24.0F / 64.0F), "the body's first corner's uv");

    near(centreOf(partOf(figure, pose, 0, "head")), glm::vec2(0.0F, 1.7F), "the head");
    near(centreOf(partOf(figure, pose, 0, "farLower")), glm::vec2(-0.25F, 0.925F), "the far forearm");
    near(centreOf(partOf(figure, pose, 0, "hand")), glm::vec2(0.25F, 0.68F), "the hand");

    std::vector<glm::vec2> sleeve;
    for (const float y : { 1.45F, 1.275F, 1.1F, 0.925F, 0.75F }) {
        sleeve.emplace_back(0.18F, y);
        sleeve.emplace_back(0.32F, y);
    }
    const rig::Part mesh = partOf(figure, pose, 0, "sleeve");
    BOOST_TEST((mesh.kind == rig::Part::Kind::Mesh));
    sameAs(mesh.positions, sleeve, "the sleeve");

    // the second skin gives the body its armour, and the first skin the arms it does not give
    const rig::Part armour = partOf(figure, pose, 1, "body");
    near(figure.images[armour.image].min, glm::vec2(0.0F, 32.0F / 64.0F), "the armour's image's top left");
    near(centreOf(partOf(figure, pose, 1, "farLower")), glm::vec2(-0.25F, 0.925F), "the far forearm in armour");
}

/**
 * The near arm's rotation keys run on past half a turn, from 180° at rest to 230° and 250°.
 * Blender's quaternions wrap there to -130° and -110°.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_turns_run_on_test) {
    const auto asset = load(FIGURE);
    const rig::Rig& figure = *asset->figures()[0].rig;
    BOOST_REQUIRE_EQUAL(asset->figures()[0].clips.size(), 1U);
    const rig::Clip& wave = asset->figures()[0].clips[0];
    BOOST_TEST(wave.name == "wave");
    BOOST_CHECK_CLOSE(wave.duration, 1.0F, 1e-3F);

    const std::size_t upper = jointNamed(figure, "nearUpper");
    BOOST_CHECK_CLOSE(std::abs(figure.joints[upper].rotation), 180.0F * DEGREE, 1e-3F);
    const auto channel = std::find_if(wave.joints.begin(), wave.joints.end(), [upper](const rig::Clip::JointChannel& keyed) {
        return keyed.joint == upper && keyed.path == rig::Clip::JointChannel::Path::Rotation;
    });
    BOOST_REQUIRE(channel != wave.joints.end());
    std::vector<float> angles;
    for (const glm::vec2& value : channel->keys.values) {
        angles.push_back(value.x / DEGREE);
    }
    BOOST_REQUIRE_GE(angles.size(), 3U);
    const float start = figure.joints[upper].rotation / DEGREE;
    BOOST_CHECK_SMALL(angles.front() - start, 1e-2F);
    BOOST_CHECK_SMALL(angles.back() - (start + 70.0F), 1e-2F);
    for (std::size_t key = 1; key < angles.size(); key++) {
        BOOST_TEST(angles[key] >= angles[key - 1] - 1e-3F, "the turn goes back between keys " << key - 1 << " and " << key);
    }
}

/**
 * The clip plays to the poses Blender keyed. At its end the near arm is turned 70° at the
 * shoulder and 40° more at the elbow, and the closed hand is shown where the forearm carries it.
 * The sleeve's elbow points lie halfway between the two bones' moves. The far arm is drawn
 * behind the body, and the body is tinted.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_figure_plays_test) {
    const auto asset = load(FIGURE);
    const rig::Rig& figure = *asset->figures()[0].rig;
    const rig::Clip& wave = asset->figures()[0].clips[0];

    const glm::vec2 shoulder(0.25F, 1.45F);
    const glm::vec2 elbow = turned(glm::vec2(0.25F, 1.1F), shoulder, 70.0F * DEGREE);
    const auto upperMove = [&](glm::vec2 point) { return turned(point, shoulder, 70.0F * DEGREE); };
    const auto lowerMove = [&](glm::vec2 point) { return turned(upperMove(point), elbow, 40.0F * DEGREE); };

    const rig::Pose early = at(figure, wave, 0.25F);
    const std::size_t hand = slotNamed(figure, "hand");
    BOOST_TEST(figure.slots[hand].names[early.slots[hand].attachment] == "open");
    BOOST_TEST(early.order == std::vector<std::uint16_t>({ 0, 1, 2, 3, 4, 5 }), boost::test_tools::per_element());

    const rig::Pose end = at(figure, wave, 1.0F);
    BOOST_REQUIRE_GE(end.slots[hand].attachment, 0);
    BOOST_TEST(figure.slots[hand].names[end.slots[hand].attachment] == "closed");
    near(centreOf(partOf(figure, end, 0, "hand")), lowerMove(glm::vec2(0.25F, 0.68F)), "the closed hand");
    BOOST_TEST(end.order == std::vector<std::uint16_t>({ 2, 3, 0, 1, 4, 5 }), boost::test_tools::per_element());

    std::vector<glm::vec2> sleeve;
    for (const float x : { 0.18F, 0.32F }) {
        sleeve.push_back(upperMove(glm::vec2(x, 1.45F)));
        sleeve.push_back(upperMove(glm::vec2(x, 1.275F)));
        sleeve.push_back((upperMove(glm::vec2(x, 1.1F)) + lowerMove(glm::vec2(x, 1.1F))) * 0.5F);
        sleeve.push_back(lowerMove(glm::vec2(x, 0.925F)));
        sleeve.push_back(lowerMove(glm::vec2(x, 0.75F)));
    }
    sameAs(partOf(figure, end, 0, "sleeve").positions, sleeve, "the bent sleeve");

    const std::size_t body = slotNamed(figure, "body");
    BOOST_CHECK_CLOSE(end.slots[body].colour.g, 0.6F, 1e-3F);
    BOOST_CHECK_CLOSE(at(figure, wave, 0.5F).slots[body].colour.g, 0.8F, 1e-3F);
}

/**
 * The effects rig holds each field the extension adds. It has the blend modes, a dark colour, and
 * a joint's shear and inheritance. Its attachments are a sequence, a linked mesh, a deform
 * target, a clipping polygon, a bounding box, a point and a path.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_effects_setup_test) {
    const auto asset = load(EFFECTS);
    BOOST_TEST(asset->notes().empty());
    const rig::Rig& effects = *asset->figures()[0].rig;

    BOOST_TEST((effects.slots[slotNamed(effects, "shade")].blend == rig::Slot::Blend::Multiply));
    BOOST_TEST((effects.slots[slotNamed(effects, "glow")].blend == rig::Slot::Blend::Additive));
    BOOST_TEST((effects.slots[slotNamed(effects, "light")].blend == rig::Slot::Blend::Screen));
    const std::optional<glm::vec3>& dark = effects.slots[slotNamed(effects, "glow")].dark;
    BOOST_REQUIRE(dark.has_value());
    BOOST_CHECK_CLOSE(dark.value_or(glm::vec3(0.0F)).z, 0.2F, 1e-3F);

    const rig::Joint& sheared = effects.joints[jointNamed(effects, "b")];
    BOOST_CHECK_CLOSE(sheared.shear.x, 0.3F, 1e-3F);
    BOOST_TEST((sheared.inherit == rig::Joint::Inherit::NoRotationOrReflection));

    const auto& spark = std::get<rig::attachment::Region>(effects.attachments[attachmentOf(effects, "spark", 0, "spark")]);
    BOOST_REQUIRE_EQUAL(spark.images.images.size(), 3U);
    BOOST_TEST(spark.images.setup == 0U);
    near(effects.images[spark.images.images[1]].min, glm::vec2(40.0F / 64.0F, 16.0F / 64.0F), "the second spark's top left");

    const std::uint32_t flag = attachmentOf(effects, "flag", 0, "flag");
    const auto& mesh = std::get<rig::attachment::Mesh>(effects.attachments[flag]);
    BOOST_REQUIRE_EQUAL(mesh.targets.size(), 1U);
    near(mesh.targets[0][4], glm::vec2(0.1F, 0.05F), "the ripple's fifth offset");
    near(mesh.targets[0][5], glm::vec2(0.1F, -0.05F), "the ripple's sixth offset");
    near(effects.images[mesh.images.images[0]].min, glm::vec2(16.0F / 64.0F, 0.0F), "the flag's image's top left");

    const auto& linked = std::get<rig::attachment::LinkedMesh>(effects.attachments[attachmentOf(effects, "flag", 1, "flag")]);
    BOOST_TEST(linked.source == flag);
    BOOST_TEST(linked.sourceDeform);
    near(effects.images[linked.images.images[0]].min, glm::vec2(32.0F / 64.0F, 0.0F), "the linked flag's image's top left");

    const rig::Pose pose = rig::rest(effects);
    std::vector<rig::Part> parts;
    rig::parts(effects, pose, 0, &parts);
    const auto clip = std::find_if(parts.begin(), parts.end(), [](const rig::Part& part) { return part.kind == rig::Part::Kind::ClipStart; });
    BOOST_REQUIRE(clip != parts.end());
    sameAs(clip->positions, { { -0.3F, 0.7F }, { 0.3F, 0.7F }, { 0.3F, 1.1F }, { -0.3F, 1.1F } }, "the mask");
    const auto& clipping = std::get<rig::attachment::Clipping>(effects.attachments[attachmentOf(effects, "mask", 0, "mask")]);
    BOOST_TEST(clipping.end == static_cast<std::int32_t>(slotNamed(effects, "light")));

    const std::optional<rig::Outline> hit = rig::outline(effects, pose, 0, static_cast<std::uint16_t>(slotNamed(effects, "hit")));
    BOOST_REQUIRE(hit.has_value());
    sameAs(hit.value_or(rig::Outline()).positions, { { -0.5F, 0.0F }, { 0.5F, 0.0F }, { 0.5F, 1.6F }, { -0.5F, 1.6F } }, "the hit box");

    // the point stands on b half a unit along its bone, facing along it
    const auto& muzzle = std::get<rig::attachment::Point>(effects.attachments[attachmentOf(effects, "muzzle", 0, "muzzle")]);
    near(muzzle.translation, glm::vec2(0.5F, 0.0F), "the muzzle");
    BOOST_CHECK_SMALL(muzzle.rotation, 1e-4F);

    const std::optional<rig::Outline> track = rig::outline(effects, pose, 0, static_cast<std::uint16_t>(slotNamed(effects, "track")));
    BOOST_REQUIRE(track.has_value());
    const rig::Outline traced = track.value_or(rig::Outline());
    BOOST_REQUIRE_EQUAL(traced.positions.size(), 6U);
    near(traced.positions[2], glm::vec2(-0.4F, 0.2F), "the path's first out handle");
    const auto& path = std::get<rig::attachment::Path>(effects.attachments[attachmentOf(effects, "track", 0, "track")]);
    BOOST_TEST(path.lengths == std::vector<float>({ 0.75F }), boost::test_tools::per_element());
}

/**
 * The effects clip keys a deform weight, a dark colour, a shear, an inheritance and a sequence,
 * each changing at its time.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_effects_plays_test) {
    const auto asset = load(EFFECTS);
    const rig::Rig& effects = *asset->figures()[0].rig;
    BOOST_REQUIRE_EQUAL(asset->figures()[0].clips.size(), 1U);
    const rig::Clip& pulse = asset->figures()[0].clips[0];
    BOOST_TEST(pulse.name == "pulse");

    const std::size_t flag = slotNamed(effects, "flag");
    const std::size_t glow = slotNamed(effects, "glow");
    const std::size_t spark = slotNamed(effects, "spark");
    const std::size_t sheared = jointNamed(effects, "b");

    const rig::Pose early = at(effects, pulse, 0.25F);
    BOOST_TEST((early.joints[sheared].inherit == rig::Joint::Inherit::NoRotationOrReflection));
    // looping from the first frame, a tenth of a second each
    BOOST_TEST(early.slots[spark].image == 2U);

    const rig::Pose end = at(effects, pulse, 1.0F);
    BOOST_TEST(end.slots[flag].deformed == static_cast<std::int32_t>(attachmentOf(effects, "flag", 0, "flag")));
    BOOST_REQUIRE_EQUAL(end.slots[flag].deform.size(), 1U);
    BOOST_CHECK_CLOSE(end.slots[flag].deform[0], 1.0F, 1e-3F);
    BOOST_CHECK_CLOSE(end.slots[glow].colour.a, 0.5F, 1e-3F);
    BOOST_CHECK_CLOSE(end.slots[glow].dark.g, 0.3F, 1e-3F);
    BOOST_CHECK_CLOSE(end.joints[sheared].shear.y, 0.4F, 1e-3F);
    BOOST_TEST((end.joints[sheared].inherit == rig::Joint::Inherit::Normal));
    BOOST_TEST(end.slots[spark].image == 2U);  // held on the third frame from 0.6s
}

/**
 * A file without V3D_rig holds no rig, and a rig's file loads as a model when no kind is asked
 * for, standing in its setup pose.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_without_the_extension_test) {
    v3d::asset::Manager assets = manager("data");
    const auto model = assets.load<v3d::asset::media::kind::Rig>("models/three_primitives.glb");
    BOOST_REQUIRE(!model.has_value());
    BOOST_TEST(model.error().reason.find("no V3D_rig") != std::string::npos);

    const auto untyped = assets.load(FIGURE);
    BOOST_REQUIRE(untyped.has_value());
    BOOST_TEST(static_cast<bool>(boost::dynamic_pointer_cast<v3d::asset::media::kind::Model>(*untyped)));
}

/**
 * A rig whose indices do not hold is refused, with the reason.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_broken_indices_test) {
    // the joints listed with a child before its parent
    refused(refusal(FIGURE, [](boost::json::object& document) {
        boost::json::array& joints = rigOf(document)["joints"].as_array();
        std::swap(joints[0], joints[1]);
    }), "comes before its parent");

    // a slot on the node that holds the figure, which is not a joint
    refused(refusal(FIGURE, [](boost::json::object& document) {
        rigOf(document)["slots"].as_array()[0].as_object()["joint"] = 16;
    }), "is not one of its joints");

    // a skin that lists a node with no attachment on it
    refused(refusal(FIGURE, [](boost::json::object& document) {
        rigOf(document)["skins"].as_array()[1].as_object()["attachments"].as_array().push_back(16);
    }), "has no V3D_rig of its own");

    // a slot that shows at rest a name no skin gives it
    refused(refusal(FIGURE, [](boost::json::object& document) {
        rigOf(document)["slots"].as_array()[5].as_object()["attachment"] = "fist";
    }), "which no skin gives it");

    // an attachment on a slot the rig does not hold
    refused(refusal(FIGURE, [](boost::json::object& document) {
        document["nodes"].as_array()[0].as_object()["extensions"].as_object()["V3D_rig"].as_object()["slot"] = 9;
    }), "is on a slot the rig does not hold");

    // a draw order key on a slot the rig does not hold
    refused(refusal(FIGURE, [](boost::json::object& document) {
        boost::json::array& channels = document["animations"].as_array()[0].as_object()["channels"].as_array();
        for (boost::json::value& channel : channels) {
            boost::json::object& target = channel.as_object()["target"].as_object();
            if (target.contains("extensions")) {
                target["extensions"].as_object()["KHR_animation_pointer"].as_object()["pointer"] = "/extensions/V3D_rig/rigs/0/slots/9/order";
                return;
            }
        }
    }), "key a slot the file does not hold");

    // a linked mesh whose source is a region
    refused(refusal(EFFECTS, [](boost::json::object& document) {
        document["nodes"].as_array()[8].as_object()["extensions"].as_object()["V3D_rig"].as_object()["source"] = 0;
    }), "is not one of its meshes");

    // a deform target that moves fewer points than its mesh has, which the file's own check finds
    refused(refusal(EFFECTS, [](boost::json::object& document) {
        boost::json::object& primitive = document["meshes"].as_array()[6].as_object()["primitives"].as_array()[0].as_object();
        primitive["targets"].as_array()[0].as_object()["POSITION"] = 6;
    }), "is not valid glTF");

    // a mesh weighted to a node that is not one of the rig's joints
    refused(refusal(EFFECTS, [](boost::json::object& document) {
        document["skins"].as_array()[0].as_object()["joints"].as_array()[2] = 10;
    }), "which is not one of the rig's joints");

    // a sequence that shows at rest a frame it does not hold
    refused(refusal(EFFECTS, [](boost::json::object& document) {
        document["nodes"].as_array()[2].as_object()["extensions"].as_object()["V3D_rig"].as_object()["sequence"].as_object()["frame"] = 3;
    }), "shows a frame at rest that it does not hold");

    // a joint that inherits in a way there is not
    refused(refusal(EFFECTS, [](boost::json::object& document) {
        document["nodes"].as_array()[3].as_object()["extensions"].as_object()["V3D_rig"].as_object()["inherit"] = 9;
    }), "five ways a joint inherits");

    // a clipping polygon that ends at a slot the rig does not hold
    refused(refusal(EFFECTS, [](boost::json::object& document) {
        document["nodes"].as_array()[11].as_object()["extensions"].as_object()["V3D_rig"].as_object()["end"] = 40;
    }), "ends at a slot the rig does not hold");

    // and the unchanged file loads, so the cases above fail for what they change
    BOOST_TEST(!refusal(FIGURE, [](boost::json::object&) {}).has_value());
    BOOST_TEST(!refusal(EFFECTS, [](boost::json::object&) {}).has_value());
}

};  // namespace
