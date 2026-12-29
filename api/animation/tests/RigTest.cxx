/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Channel.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace rig = v3d::animation::rig;
using Interpolation = v3d::animation::Channel::Interpolation;

namespace {

constexpr float QUARTER = glm::half_pi<float>();

// joint indices of the arm
constexpr std::uint16_t ROOT = 0;
constexpr std::uint16_t SHOULDER = 1;
constexpr std::uint16_t ELBOW = 2;
constexpr std::uint16_t HAND = 3;
constexpr std::uint16_t CAPE = 4;

// slot indices of the arm
constexpr std::uint16_t UPPER = 0;
constexpr std::uint16_t LOWER = 1;
constexpr std::uint16_t FIST = 2;
constexpr std::uint16_t CLOAK = 3;

// attachment indices of the arm
constexpr std::uint32_t UPPER_REGION = 0;
constexpr std::uint32_t LOWER_REGION = 1;
constexpr std::uint32_t OPEN_HAND = 2;
constexpr std::uint32_t CLOSED_HAND = 3;
constexpr std::uint32_t GLOVED_HAND = 4;
constexpr std::uint32_t CLOAK_REGION = 5;

bool near(glm::vec2 got, glm::vec2 want) {
    return glm::length(got - want) < 1e-4F;
}

bool near(float got, float want) {
    return std::abs(got - want) < 1e-4F;
}

glm::vec2 origin(const glm::mat3& matrix) {
    return glm::vec2(matrix[2]);
}

rig::Joint joint(const std::string& name, std::int32_t parent, glm::vec2 translation) {
    rig::Joint made;
    made.name = name;
    made.parent = parent;
    made.translation = translation;
    return made;
}

rig::Slot slot(const std::string& name, std::uint16_t on, std::vector<std::string> names) {
    rig::Slot made;
    made.name = name;
    made.joint = on;
    made.names = std::move(names);
    made.attachment = made.names.empty() ? -1 : 0;
    return made;
}

rig::attachment::Region region(glm::vec2 translation, glm::vec2 size, std::uint32_t image) {
    rig::attachment::Region made;
    made.translation = translation;
    made.size = size;
    made.images.images = { image };
    return made;
}

/**
 * An arm along +x: a shoulder at the origin, an elbow two along, and a hand two further. The
 * upper and lower arm are regions, the hand shows an open or a closed region, and a second skin
 * gloves the hand and adds a cape on a joint it owns.
 **/
rig::Rig arm() {
    rig::Rig made;
    made.joints = { joint("root", -1, glm::vec2(0.0F)), joint("shoulder", ROOT, glm::vec2(0.0F)), joint("elbow", SHOULDER, glm::vec2(2.0F, 0.0F)),
                    joint("hand", ELBOW, glm::vec2(2.0F, 0.0F)), joint("cape", ROOT, glm::vec2(0.0F, 1.0F)) };
    made.slots = { slot("upper", SHOULDER, { "upper" }), slot("lower", ELBOW, { "lower" }), slot("hand", HAND, { "open", "fist" }),
                   slot("cloak", CAPE, { "cloak" }) };
    made.images = { rig::Image{ .texture = "arm", .min = glm::vec2(0.0F), .max = glm::vec2(0.5F) },
                    rig::Image{ .texture = "arm", .min = glm::vec2(0.5F), .max = glm::vec2(1.0F) } };
    made.attachments = { region(glm::vec2(1.0F, 0.0F), glm::vec2(2.0F, 1.0F), 0), region(glm::vec2(1.0F, 0.0F), glm::vec2(2.0F, 1.0F), 0),
                         region(glm::vec2(0.0F), glm::vec2(1.0F), 1), region(glm::vec2(0.0F), glm::vec2(0.5F), 1), region(glm::vec2(0.0F), glm::vec2(1.5F), 1),
                         region(glm::vec2(0.0F), glm::vec2(1.0F), 0) };
    rig::Skin plain;
    plain.name = "default";
    plain.attachments = { { { UPPER, 0 }, UPPER_REGION }, { { LOWER, 0 }, LOWER_REGION }, { { FIST, 0 }, OPEN_HAND }, { { FIST, 1 }, CLOSED_HAND } };
    rig::Skin gloved;
    gloved.name = "gloved";
    gloved.attachments = { { { FIST, 0 }, GLOVED_HAND }, { { CLOAK, 0 }, CLOAK_REGION } };
    gloved.joints = { CAPE };
    made.skins = { plain, gloved };
    return made;
}

rig::Clip::Keys<glm::vec2> linear(float from, float to) {
    rig::Clip::Keys<glm::vec2> keys;
    keys.times = { 0.0F, 1.0F };
    keys.values = { glm::vec2(from), glm::vec2(to) };
    return keys;
}

/**
 * The shoulder and the elbow each turning a quarter over a second, the hand closing at one
 * second, and the lower arm drawn behind the upper from one second.
 **/
rig::Clip reach() {
    rig::Clip clip;
    clip.name = "reach";
    clip.duration = 1.0F;
    clip.joints = { rig::Clip::JointChannel{ .joint = SHOULDER, .path = rig::Clip::JointChannel::Path::Rotation, .keys = linear(0.0F, QUARTER) },
                    rig::Clip::JointChannel{ .joint = ELBOW, .path = rig::Clip::JointChannel::Path::Rotation, .keys = linear(0.0F, QUARTER) } };
    clip.attachments = { rig::Clip::AttachmentTrack{ .slot = FIST, .keys = { .times = { 0.0F, 1.0F }, .values = { 0, 1 } } } };
    clip.order = { .times = { 0.0F, 1.0F }, .values = { {}, { LOWER, UPPER, FIST, CLOAK } } };
    return clip;
}

rig::Pose sampled(const rig::Rig& made, const rig::Clip& clip, float time) {
    rig::Pose pose = rest(made);
    sample(made, clip, time, &pose);
    return pose;
}

std::vector<rig::Part> drawn(const rig::Rig& made, const rig::Pose& pose, std::size_t skin = 0) {
    std::vector<rig::Part> out;
    parts(made, pose, skin, &out);
    return out;
}

const rig::Part* partOf(const std::vector<rig::Part>& out, std::uint16_t slot) {
    for (const rig::Part& part : out) {
        if (part.slot == slot && (part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh)) {
            return &part;
        }
    }
    return nullptr;
}

std::vector<std::uint16_t> slotsOf(const std::vector<rig::Part>& out) {
    std::vector<std::uint16_t> slots;
    slots.reserve(out.size());
    for (const rig::Part& part : out) {
        slots.push_back(part.slot);
    }
    return slots;
}

glm::vec2 handAt(const rig::Rig& made, const rig::Pose& pose) {
    std::vector<glm::mat3> placed;
    world(made, pose, &placed);
    return origin(placed[HAND]);
}

/**
 * A mesh of three vertices: one on the shoulder alone, one on the elbow alone, and one three
 * along weighted half to each.
 **/
rig::attachment::Mesh sleeve() {
    rig::attachment::Mesh mesh;
    mesh.vertices.positions = { glm::vec2(1.0F, 0.0F), glm::vec2(4.0F, 0.0F), glm::vec2(3.0F, 0.0F) };
    mesh.vertices.influences = { { { SHOULDER, 1.0F } }, { { ELBOW, 1.0F } }, { { SHOULDER, 0.5F }, { ELBOW, 0.5F } } };
    mesh.uvs = { glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(1.0F) };
    mesh.triangles = { 0, 1, 2 };
    mesh.images.images = { 0 };
    return mesh;
}

/**
 * The lower arm's first target weighted from nothing to whole over a second.
 **/
rig::Clip::DeformChannel bend() {
    return rig::Clip::DeformChannel{ .slot = LOWER, .attachment = LOWER_REGION, .interpolation = Interpolation::Linear, .times = { 0.0F, 1.0F },
                                     .weights = { 0.0F, 1.0F } };
}

BOOST_AUTO_TEST_SUITE(rig_test)

BOOST_AUTO_TEST_CASE(rest_stands_in_the_setup_pose) {
    const rig::Rig made = arm();
    const rig::Pose pose = rest(made);
    BOOST_TEST(pose.joints.size() == made.joints.size());
    BOOST_TEST(pose.slots[FIST].attachment == 0);
    BOOST_TEST((pose.order == std::vector<std::uint16_t>{ UPPER, LOWER, FIST, CLOAK }));
    BOOST_TEST(near(handAt(made, pose), glm::vec2(4.0F, 0.0F)));
}

BOOST_AUTO_TEST_CASE(a_two_bone_arm_puts_its_hand_where_the_clip_says) {
    const rig::Rig made = arm();
    // at half a second the shoulder is turned an eighth, and the elbow an eighth further
    const float half = std::sqrt(0.5F) * 2.0F;
    BOOST_TEST(near(handAt(made, sampled(made, reach(), 0.5F)), glm::vec2(half, half + 2.0F)));
    // at a second the upper arm points up and the lower arm back along -x
    BOOST_TEST(near(handAt(made, sampled(made, reach(), 1.0F)), glm::vec2(-2.0F, 2.0F)));
}

BOOST_AUTO_TEST_CASE(a_cubic_spline_follows_its_tangents) {
    const rig::Rig made = arm();
    rig::Clip clip;
    rig::Clip::Keys<glm::vec2> keys;
    keys.interpolation = Interpolation::CubicSpline;
    keys.times = { 0.0F, 1.0F };
    // flat tangents either side of both keys
    keys.values = { glm::vec2(0.0F), glm::vec2(0.0F), glm::vec2(0.0F), glm::vec2(0.0F), glm::vec2(2.0F, 0.0F), glm::vec2(0.0F) };
    clip.joints = { rig::Clip::JointChannel{ .joint = ROOT, .path = rig::Clip::JointChannel::Path::Translation, .keys = keys } };
    BOOST_TEST(near(sampled(made, clip, 0.5F).joints[ROOT].translation, glm::vec2(1.0F, 0.0F)));
    BOOST_TEST(near(sampled(made, clip, 0.25F).joints[ROOT].translation, glm::vec2(0.3125F, 0.0F)));
}

BOOST_AUTO_TEST_CASE(an_attachment_track_swaps_a_part) {
    const rig::Rig made = arm();
    BOOST_TEST(partOf(drawn(made, sampled(made, reach(), 0.5F)), FIST)->attachment == OPEN_HAND);
    BOOST_TEST(partOf(drawn(made, sampled(made, reach(), 1.0F)), FIST)->attachment == CLOSED_HAND);
}

BOOST_AUTO_TEST_CASE(an_attachment_of_none_shows_nothing_and_a_name_past_the_slots_is_skipped) {
    const rig::Rig made = arm();
    rig::Clip clip;
    clip.attachments = { rig::Clip::AttachmentTrack{ .slot = FIST, .keys = { .times = { 0.0F }, .values = { -1 } } },
                         rig::Clip::AttachmentTrack{ .slot = UPPER, .keys = { .times = { 0.0F }, .values = { 5 } } } };
    const rig::Pose pose = sampled(made, clip, 0.0F);
    BOOST_TEST(partOf(drawn(made, pose), FIST) == nullptr);
    BOOST_TEST(pose.slots[UPPER].attachment == 0);
}

BOOST_AUTO_TEST_CASE(a_draw_order_track_reorders_two_parts) {
    const rig::Rig made = arm();
    BOOST_TEST((slotsOf(drawn(made, sampled(made, reach(), 0.5F))) == std::vector<std::uint16_t>{ UPPER, LOWER, FIST }));
    BOOST_TEST((slotsOf(drawn(made, sampled(made, reach(), 1.0F))) == std::vector<std::uint16_t>{ LOWER, UPPER, FIST }));
}

BOOST_AUTO_TEST_CASE(a_draw_order_key_that_does_not_list_every_slot_once_is_skipped) {
    const rig::Rig made = arm();
    rig::Clip clip;
    clip.order = { .times = { 0.0F }, .values = { { LOWER, LOWER, FIST, CLOAK } } };
    BOOST_TEST((sampled(made, clip, 0.0F).order == std::vector<std::uint16_t>{ UPPER, LOWER, FIST, CLOAK }));
}

BOOST_AUTO_TEST_CASE(a_region_stands_on_its_joint_and_samples_its_image) {
    const rig::Rig made = arm();
    const std::vector<rig::Part> still = drawn(made, rest(made));
    const rig::Part* upper = partOf(still, UPPER);
    BOOST_REQUIRE(upper != nullptr);
    BOOST_TEST((upper->kind == rig::Part::Kind::Region));
    BOOST_REQUIRE(upper->positions.size() == 4U);
    BOOST_TEST(near(upper->positions[0], glm::vec2(0.0F, -0.5F)));
    BOOST_TEST(near(upper->positions[2], glm::vec2(2.0F, 0.5F)));
    // the image is the first quarter of its texture, and the bottom left corner takes its bottom
    BOOST_TEST(near(upper->uvs[0], glm::vec2(0.0F, 0.5F)));
    BOOST_TEST(near(upper->uvs[2], glm::vec2(0.5F, 0.0F)));
    BOOST_TEST((upper->indices == std::vector<std::uint16_t>{ 0, 1, 2, 0, 2, 3 }));

    // a quarter turn at the shoulder turns the region with it
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].rotation = QUARTER;
    const std::vector<rig::Part> moved = drawn(made, pose);
    const rig::Part* turned = partOf(moved, UPPER);
    BOOST_TEST(near(turned->positions[0], glm::vec2(0.5F, 0.0F)));
    BOOST_TEST(near(turned->positions[2], glm::vec2(-0.5F, 2.0F)));
}

BOOST_AUTO_TEST_CASE(a_vertex_weighted_half_to_two_joints_lands_between_them) {
    rig::Rig made = arm();
    made.attachments[LOWER_REGION] = sleeve();
    rig::Pose pose = rest(made);
    pose.joints[ELBOW].rotation = QUARTER;
    const std::vector<rig::Part> out = drawn(made, pose);
    const rig::Part* part = partOf(out, LOWER);
    BOOST_REQUIRE(part != nullptr);
    BOOST_TEST((part->kind == rig::Part::Kind::Mesh));
    BOOST_TEST(near(part->positions[0], glm::vec2(1.0F, 0.0F)));
    BOOST_TEST(near(part->positions[1], glm::vec2(2.0F, 2.0F)));
    // the shoulder leaves the vertex at three along, the elbow takes it to one above the elbow
    BOOST_TEST(near(part->positions[2], glm::vec2(2.5F, 0.5F)));
    BOOST_TEST((part->indices == std::vector<std::uint16_t>{ 0, 1, 2 }));
    BOOST_TEST(near(part->uvs[1], glm::vec2(0.5F, 0.0F)));
}

BOOST_AUTO_TEST_CASE(an_unweighted_mesh_moves_with_its_slots_joint) {
    rig::Rig made = arm();
    rig::attachment::Mesh mesh = sleeve();
    mesh.vertices.influences.clear();
    made.attachments[LOWER_REGION] = mesh;
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].translation = glm::vec2(0.0F, 1.0F);
    BOOST_TEST(near(partOf(drawn(made, pose), LOWER)->positions[1], glm::vec2(4.0F, 1.0F)));
}

BOOST_AUTO_TEST_CASE(a_skin_swap_keeps_the_pose) {
    const rig::Rig made = arm();
    const rig::Pose pose = sampled(made, reach(), 0.0F);
    const std::vector<rig::Part> plain = drawn(made, pose, 0);
    const std::vector<rig::Part> gloved = drawn(made, pose, 1);
    BOOST_TEST(partOf(plain, FIST)->attachment == OPEN_HAND);
    BOOST_TEST(partOf(gloved, FIST)->attachment == GLOVED_HAND);
    // the slots the second skin does not name fall back to the default skin, where they were
    BOOST_TEST(partOf(gloved, UPPER)->positions == partOf(plain, UPPER)->positions);
    BOOST_TEST(near(partOf(gloved, FIST)->positions[0], partOf(plain, FIST)->positions[0] + glm::vec2(-0.25F)));
}

BOOST_AUTO_TEST_CASE(a_joint_a_skin_owns_is_shown_only_with_that_skin) {
    const rig::Rig made = arm();
    BOOST_TEST(partOf(drawn(made, rest(made), 0), CLOAK) == nullptr);
    BOOST_TEST(partOf(drawn(made, rest(made), 1), CLOAK) != nullptr);
}

BOOST_AUTO_TEST_CASE(blending_two_clips_mixes_the_joints_and_takes_the_heavier_ones_choices) {
    const rig::Rig made = arm();
    const rig::Pose open = sampled(made, reach(), 0.0F);
    const rig::Pose closed = sampled(made, reach(), 1.0F);

    const rig::Pose light = blend(open, closed, 0.25F);
    BOOST_TEST(near(light.joints[SHOULDER].rotation, QUARTER * 0.25F));
    BOOST_TEST(light.slots[FIST].attachment == 0);
    BOOST_TEST((light.order == open.order));

    const rig::Pose heavy = blend(open, closed, 0.75F);
    BOOST_TEST(near(heavy.joints[SHOULDER].rotation, QUARTER * 0.75F));
    BOOST_TEST(heavy.slots[FIST].attachment == 1);
    BOOST_TEST((heavy.order == closed.order));
}

BOOST_AUTO_TEST_CASE(blending_turns_the_short_way_round) {
    const rig::Rig made = arm();
    rig::Pose from = rest(made);
    rig::Pose to = rest(made);
    from.joints[SHOULDER].rotation = glm::pi<float>() - 0.1F;
    to.joints[SHOULDER].rotation = -glm::pi<float>() + 0.1F;
    const float mixed = blend(from, to, 0.5F).joints[SHOULDER].rotation;
    BOOST_TEST(near(std::abs(std::remainder(mixed, 2.0F * glm::pi<float>())), glm::pi<float>()));
}

BOOST_AUTO_TEST_CASE(a_keyed_colour_and_dark_colour_change_at_their_times) {
    rig::Rig made = arm();
    made.slots[UPPER].dark = glm::vec3(0.0F);
    rig::Clip clip;
    rig::Clip::Keys<glm::vec4> colour;
    colour.interpolation = Interpolation::Step;
    colour.times = { 0.0F, 1.0F };
    colour.values = { glm::vec4(1.0F), glm::vec4(1.0F, 0.0F, 0.0F, 1.0F) };
    rig::Clip::Keys<glm::vec4> dark = colour;
    dark.values = { glm::vec4(0.0F), glm::vec4(0.0F, 0.0F, 0.5F, 0.0F) };
    clip.colours = { rig::Clip::ColourChannel{ .slot = UPPER, .path = rig::Clip::ColourChannel::Path::Colour, .keys = colour },
                     rig::Clip::ColourChannel{ .slot = UPPER, .path = rig::Clip::ColourChannel::Path::Dark, .keys = dark } };
    const rig::Part before = *partOf(drawn(made, sampled(made, clip, 0.9F)), UPPER);
    const rig::Part after = *partOf(drawn(made, sampled(made, clip, 1.0F)), UPPER);
    BOOST_TEST((before.colour == glm::vec4(1.0F)));
    BOOST_TEST((after.colour == glm::vec4(1.0F, 0.0F, 0.0F, 1.0F)));
    BOOST_TEST((after.dark.value_or(glm::vec3(-1.0F)) == glm::vec3(0.0F, 0.0F, 0.5F)));
    // a slot without a dark colour gives none, whatever its pose holds
    BOOST_TEST(!partOf(drawn(made, rest(made)), LOWER)->dark.has_value());
}

BOOST_AUTO_TEST_CASE(a_part_takes_its_slots_blend_mode_and_its_attachments_colour) {
    rig::Rig made = arm();
    made.slots[LOWER].blend = rig::Slot::Blend::Multiply;
    made.slots[LOWER].colour = glm::vec4(0.5F, 1.0F, 1.0F, 1.0F);
    std::get<rig::attachment::Region>(made.attachments[LOWER_REGION]).colour = glm::vec4(1.0F, 0.5F, 1.0F, 0.5F);
    const std::vector<rig::Part> out = drawn(made, rest(made));
    const rig::Part* part = partOf(out, LOWER);
    BOOST_TEST((part->blend == rig::Slot::Blend::Multiply));
    BOOST_TEST((part->colour == glm::vec4(0.5F, 0.5F, 1.0F, 0.5F)));
}

BOOST_AUTO_TEST_CASE(a_deform_key_bends_a_mesh_at_its_time) {
    rig::Rig made = arm();
    rig::attachment::Mesh mesh = sleeve();
    mesh.targets = { { glm::vec2(0.0F, 1.0F), glm::vec2(0.0F), glm::vec2(0.0F) } };
    made.attachments[LOWER_REGION] = mesh;
    rig::Clip clip;
    clip.deforms = { bend() };
    BOOST_TEST(near(partOf(drawn(made, sampled(made, clip, 0.0F)), LOWER)->positions[0], glm::vec2(1.0F, 0.0F)));
    BOOST_TEST(near(partOf(drawn(made, sampled(made, clip, 0.5F)), LOWER)->positions[0], glm::vec2(1.0F, 0.5F)));
    BOOST_TEST(near(partOf(drawn(made, sampled(made, clip, 1.0F)), LOWER)->positions[0], glm::vec2(1.0F, 1.0F)));
}

/**
 * One clip can bend a mesh of each skin in one slot, and whichever the slot shows is bent.
 **/
BOOST_AUTO_TEST_CASE(a_clip_bends_each_of_the_meshes_a_slot_shows) {
    rig::Rig made = arm();
    rig::attachment::Mesh mesh = sleeve();
    mesh.targets = { { glm::vec2(0.0F, 1.0F), glm::vec2(0.0F), glm::vec2(0.0F) } };
    made.attachments[LOWER_REGION] = mesh;
    // the other skin's has a target more
    mesh.targets.push_back({ glm::vec2(4.0F, 0.0F), glm::vec2(0.0F), glm::vec2(0.0F) });
    made.attachments[GLOVED_HAND] = mesh;
    made.skins[1].attachments[{ LOWER, 0 }] = GLOVED_HAND;
    rig::Clip clip;
    clip.deforms = { bend(), { .slot = LOWER, .attachment = GLOVED_HAND, .times = { 0.0F, 1.0F }, .weights = { 0.0F, 0.0F, 1.0F, 0.5F } } };
    for (const bool turned : { false, true }) {
        if (turned) {
            std::swap(clip.deforms[0], clip.deforms[1]);
        }
        const rig::Pose pose = sampled(made, clip, 0.5F);
        BOOST_TEST(near(partOf(drawn(made, pose, 0), LOWER)->positions[0], glm::vec2(1.0F, 0.5F)));
        BOOST_TEST(near(partOf(drawn(made, pose, 1), LOWER)->positions[0], glm::vec2(2.0F, 0.5F)));
    }
}

BOOST_AUTO_TEST_CASE(a_linked_mesh_moves_with_its_source) {
    rig::Rig made = arm();
    rig::attachment::Mesh mesh = sleeve();
    mesh.targets = { { glm::vec2(0.0F, 1.0F), glm::vec2(0.0F), glm::vec2(0.0F) } };
    made.attachments[LOWER_REGION] = mesh;
    rig::attachment::LinkedMesh linked;
    linked.source = LOWER_REGION;
    linked.images.images = { 1 };
    made.attachments.emplace_back(linked);
    const auto linkedIndex = static_cast<std::uint32_t>(made.attachments.size() - 1);
    made.skins[1].attachments[{ LOWER, 0 }] = linkedIndex;

    rig::Clip clip;
    clip.joints = { rig::Clip::JointChannel{ .joint = ELBOW, .path = rig::Clip::JointChannel::Path::Rotation, .keys = linear(0.0F, QUARTER) } };
    clip.deforms = { bend() };
    const rig::Pose pose = sampled(made, clip, 1.0F);
    const rig::Part source = *partOf(drawn(made, pose, 0), LOWER);
    const rig::Part link = *partOf(drawn(made, pose, 1), LOWER);
    BOOST_TEST(link.attachment == linkedIndex);
    BOOST_TEST(link.positions == source.positions);
    BOOST_TEST(link.image == 1U);
    BOOST_TEST(near(link.uvs[2], glm::vec2(1.0F)));

    // a linked mesh with deform keys of its own is not bent by its source's
    std::get<rig::attachment::LinkedMesh>(made.attachments[linkedIndex]).sourceDeform = false;
    BOOST_TEST(near(partOf(drawn(made, pose, 1), LOWER)->positions[0], glm::vec2(1.0F, 0.0F)));
}

BOOST_AUTO_TEST_CASE(a_sequence_shows_its_image_at_a_time) {
    rig::Rig made = arm();
    made.images.push_back(rig::Image{ .texture = "frames" });
    std::get<rig::attachment::Region>(made.attachments[UPPER_REGION]).images.images = { 0, 1, 2 };
    const auto at = [&](rig::Clip::SequenceTrack::Mode mode, float time) {
        rig::Clip clip;
        const rig::Clip::SequenceTrack::Key key{ .mode = mode, .image = 0, .delay = 0.1F };
        clip.sequences = { rig::Clip::SequenceTrack{ .slot = UPPER, .attachment = UPPER_REGION, .keys = { .times = { 0.0F }, .values = { key } } } };
        return partOf(drawn(made, sampled(made, clip, time)), UPPER)->image;
    };
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::Hold, 0.25F) == 0U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::Loop, 0.25F) == 2U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::Loop, 0.35F) == 0U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::Once, 0.55F) == 2U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::Pingpong, 0.35F) == 1U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::OnceReverse, 0.15F) == 1U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::LoopReverse, 0.35F) == 2U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::PingpongReverse, 0.05F) == 2U);
    BOOST_TEST(at(rig::Clip::SequenceTrack::Mode::PingpongReverse, 0.25F) == 0U);
    // without a sequence track the setup image shows
    BOOST_TEST(partOf(drawn(made, rest(made)), UPPER)->image == 0U);
}

BOOST_AUTO_TEST_CASE(a_joint_that_does_not_inherit_its_parents_rotation_keeps_its_own) {
    const rig::Rig made = arm();
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].rotation = QUARTER;
    // inheriting everything, the lower arm turns with the upper and the hand is above the shoulder
    BOOST_TEST(near(handAt(made, pose), glm::vec2(0.0F, 4.0F)));
    for (const rig::Joint::Inherit inherit : { rig::Joint::Inherit::OnlyTranslation, rig::Joint::Inherit::NoRotationOrReflection }) {
        pose.joints[ELBOW].inherit = inherit;
        BOOST_TEST(near(handAt(made, pose), glm::vec2(2.0F, 2.0F)));
    }
}

BOOST_AUTO_TEST_CASE(a_parent_with_no_x_axis_leaves_a_child_its_y_axis) {
    const rig::Rig made = arm();
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].scale = glm::vec2(0.0F, 1.0F);
    pose.joints[ELBOW].inherit = rig::Joint::Inherit::NoRotationOrReflection;
    pose.joints[HAND].translation = glm::vec2(2.0F, 3.0F);
    // the shoulder flattens the elbow onto its y axis, so only the hand's y moves it
    BOOST_TEST(near(handAt(made, pose), glm::vec2(0.0F, 3.0F)));
}

BOOST_AUTO_TEST_CASE(a_joint_that_does_not_inherit_scale_keeps_its_length) {
    const rig::Rig made = arm();
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].scale = glm::vec2(2.0F);
    pose.joints[SHOULDER].rotation = QUARTER;
    // the elbow stands where the scaled upper arm ends, and the hand a length of two beyond it
    BOOST_TEST(near(handAt(made, pose), glm::vec2(0.0F, 8.0F)));
    for (const rig::Joint::Inherit inherit : { rig::Joint::Inherit::NoScale, rig::Joint::Inherit::NoScaleOrReflection }) {
        pose.joints[ELBOW].inherit = inherit;
        BOOST_TEST(near(handAt(made, pose), glm::vec2(0.0F, 6.0F)));
    }
    // OnlyTranslation drops the turn as well
    pose.joints[ELBOW].inherit = rig::Joint::Inherit::OnlyTranslation;
    BOOST_TEST(near(handAt(made, pose), glm::vec2(2.0F, 4.0F)));
}

BOOST_AUTO_TEST_CASE(no_scale_keeps_a_mirroring_and_no_scale_or_reflection_drops_it) {
    rig::Rig made = arm();
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].scale = glm::vec2(1.0F, -1.0F);
    made.joints[HAND].translation = glm::vec2(0.0F, 1.0F);
    pose.joints[HAND].translation = glm::vec2(0.0F, 1.0F);
    // the elbow's y axis points down under the mirrored shoulder
    pose.joints[ELBOW].inherit = rig::Joint::Inherit::NoScale;
    BOOST_TEST(near(handAt(made, pose), glm::vec2(2.0F, -1.0F)));
    pose.joints[ELBOW].inherit = rig::Joint::Inherit::NoScaleOrReflection;
    BOOST_TEST(near(handAt(made, pose), glm::vec2(2.0F, 1.0F)));
}

BOOST_AUTO_TEST_CASE(a_shear_turns_a_joints_y_axis) {
    const rig::Rig made = arm();
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].shear = glm::vec2(0.0F, glm::quarter_pi<float>());
    std::vector<glm::mat3> placed;
    world(made, pose, &placed);
    const float half = std::sqrt(0.5F);
    BOOST_TEST(near(glm::vec2(placed[SHOULDER][0]), glm::vec2(1.0F, 0.0F)));
    BOOST_TEST(near(glm::vec2(placed[SHOULDER][1]), glm::vec2(-half, half)));
}

BOOST_AUTO_TEST_CASE(a_keyed_inheritance_changes_at_its_time) {
    const rig::Rig made = arm();
    rig::Clip clip = reach();
    clip.joints.pop_back();
    const std::vector<rig::Joint::Inherit> inherits{ rig::Joint::Inherit::Normal, rig::Joint::Inherit::OnlyTranslation };
    clip.inherits = { rig::Clip::InheritTrack{ .joint = ELBOW, .keys = { .times = { 0.0F, 0.5F }, .values = inherits } } };
    BOOST_TEST((sampled(made, clip, 0.25F).joints[ELBOW].inherit == rig::Joint::Inherit::Normal));
    const rig::Pose pose = sampled(made, clip, 1.0F);
    BOOST_TEST((pose.joints[ELBOW].inherit == rig::Joint::Inherit::OnlyTranslation));
    BOOST_TEST(near(handAt(made, pose), glm::vec2(2.0F, 2.0F)));
}

BOOST_AUTO_TEST_CASE(a_clipping_attachment_clips_from_its_slot_to_its_end_slot) {
    rig::Rig made = arm();
    rig::attachment::Clipping clip;
    clip.vertices.positions = { glm::vec2(0.0F), glm::vec2(3.0F, 0.0F), glm::vec2(0.0F, 3.0F) };
    clip.end = LOWER + 1;
    clip.outside = true;
    made.attachments.emplace_back(clip);
    made.slots.insert(made.slots.begin(), slot("mask", ROOT, { "mask" }));
    // every slot moves up one
    rig::Skin& plain = made.skins[0];
    rig::Skin moved;
    moved.name = plain.name;
    for (const auto& [key, attachment] : plain.attachments) {
        moved.attachments[{ static_cast<std::uint16_t>(key.first + 1), key.second }] = attachment;
    }
    moved.attachments[{ 0, 0 }] = static_cast<std::uint32_t>(made.attachments.size() - 1);
    plain = moved;

    const std::vector<rig::Part> out = drawn(made, rest(made));
    BOOST_REQUIRE(out.size() == 5U);
    BOOST_TEST((out[0].kind == rig::Part::Kind::ClipStart));
    BOOST_TEST(out[0].outside);
    BOOST_TEST(out[0].positions.size() == 3U);
    BOOST_TEST(out[1].slot == UPPER + 1);
    BOOST_TEST(out[2].slot == LOWER + 1);
    BOOST_TEST((out[3].kind == rig::Part::Kind::ClipEnd));
    BOOST_TEST(out[4].slot == FIST + 1);

    // with no end slot the clip runs to the end of the order
    std::get<rig::attachment::Clipping>(made.attachments.back()).end = -1;
    const std::vector<rig::Part> open = drawn(made, rest(made));
    BOOST_REQUIRE(open.size() == 5U);
    BOOST_TEST((open.back().kind == rig::Part::Kind::ClipEnd));
}

BOOST_AUTO_TEST_CASE(parts_reuse_the_list_they_are_given) {
    const rig::Rig made = arm();
    std::vector<rig::Part> out(10);
    parts(made, rest(made), 0, &out);
    BOOST_TEST(out.size() == 3U);
    parts(made, rest(made), 1, &out);
    BOOST_TEST(out.size() == 4U);
}

BOOST_AUTO_TEST_CASE(outlines_place_a_bounding_box_a_point_and_a_path) {
    rig::Rig made = arm();
    rig::attachment::BoundingBox box;
    box.vertices.positions = { glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 1.0F) };
    rig::attachment::Point point;
    point.translation = glm::vec2(1.0F, 0.0F);
    point.rotation = QUARTER;
    rig::attachment::Path path;
    path.vertices.positions = { glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(2.0F, 0.0F) };
    path.lengths = { 2.0F };
    made.attachments[UPPER_REGION] = box;
    made.attachments[LOWER_REGION] = point;
    made.attachments[CLOSED_HAND] = path;
    rig::Pose pose = rest(made);
    pose.joints[SHOULDER].rotation = QUARTER;
    pose.slots[FIST].attachment = 1;

    // none of the three is drawn
    BOOST_TEST(drawn(made, pose).empty());

    const rig::Outline hit = outline(made, pose, 0, UPPER).value_or(rig::Outline{});
    BOOST_REQUIRE(hit.positions.size() == 3U);
    BOOST_TEST(near(hit.positions[1], glm::vec2(0.0F, 1.0F)));

    // the point stands one along the elbow, which the shoulder has turned to point up, and its
    // own quarter turn points it along -x
    const rig::Outline spot = outline(made, pose, 0, LOWER).value_or(rig::Outline{});
    BOOST_REQUIRE(spot.positions.size() == 1U);
    BOOST_TEST(near(spot.positions[0], glm::vec2(0.0F, 3.0F)));
    BOOST_TEST(near(glm::vec2(std::cos(spot.rotation), std::sin(spot.rotation)), glm::vec2(-1.0F, 0.0F)));

    const rig::Outline curve = outline(made, pose, 0, FIST).value_or(rig::Outline{});
    BOOST_REQUIRE(curve.positions.size() == 3U);
    BOOST_TEST(near(curve.positions[2], glm::vec2(0.0F, 2.0F)));

    BOOST_TEST(!outline(made, pose, 0, CLOAK).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
