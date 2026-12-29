/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Mixer.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Layers.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Region.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace rig = v3d::animation::rig;
using v3d::animation::Mixer;

namespace {

constexpr std::uint16_t LEG = 0;
constexpr std::uint16_t ARM = 1;

// the body stands on the leg and the hand on the arm
constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t HAND = 1;

// what the hand can show
constexpr std::int32_t OPEN = 0;
constexpr std::int32_t FIST = 1;
constexpr std::int32_t KNIFE = 2;

// attachments
constexpr std::int32_t BELLY = 0;
constexpr std::int32_t CLOAK = 1;
constexpr std::uint32_t FLAME = 2;

using Order = std::vector<std::uint16_t>;

rig::Rig figure() {
    rig::Rig made;
    made.joints.resize(2);
    made.slots.resize(2);
    made.slots[BODY].joint = LEG;
    made.slots[HAND].joint = ARM;
    made.slots[HAND].names = { "open", "fist", "knife" };
    made.slots[HAND].attachment = OPEN;
    rig::attachment::Mesh mesh;
    mesh.targets.resize(1);
    rig::attachment::Region flame;
    flame.images.images = { 0, 1, 2 };
    made.attachments = { mesh, mesh, flame };
    return made;
}

/**
 * A clip that moves a joint along x from 0 to a distance over a second.
 **/
rig::Clip moving(std::uint16_t joint, float distance) {
    rig::Clip clip;
    clip.duration = 1.0F;
    clip.joints = { { .joint = joint, .keys = { .times = { 0.0F, 1.0F }, .values = { glm::vec2(0.0F), glm::vec2(distance, 0.0F) } } } };
    return clip;
}

/**
 * A still clip that shows one thing in the hand.
 **/
rig::Clip showing(std::int32_t name) {
    rig::Clip clip;
    clip.attachments = { { .slot = HAND, .keys = { .times = { 0.0F }, .values = { name } } } };
    return clip;
}

/**
 * A still clip that draws the slots in an order.
 **/
rig::Clip ordered(const Order& order) {
    rig::Clip clip;
    clip.order = { .times = { 0.0F }, .values = { order } };
    return clip;
}

/**
 * A still clip that bends one of the body's meshes by a weight.
 **/
rig::Clip bent(std::int32_t mesh, float weight) {
    rig::Clip clip;
    clip.deforms = { { .slot = BODY, .attachment = static_cast<std::uint32_t>(mesh), .times = { 0.0F }, .weights = { weight } } };
    return clip;
}

/**
 * A clip that takes the body's red from one value to another over a second.
 **/
rig::Clip reddening(float from, float to) {
    rig::Clip clip;
    clip.colours = { { .slot = BODY, .keys = { .times = { 0.0F, 1.0F }, .values = { glm::vec4(from, 1.0F, 1.0F, 1.0F), glm::vec4(to, 1.0F, 1.0F, 1.0F) } } } };
    return clip;
}

rig::Pose sampled(const Mixer& mixer, const std::vector<rig::Clip>& clips) {
    const rig::Rig made = figure();
    rig::Pose pose = rest(made);
    sample(made, mixer, clips, &pose);
    return pose;
}

std::int32_t hand(const Mixer& mixer, const std::vector<rig::Clip>& clips) {
    return sampled(mixer, clips).slots[HAND].attachment;
}

bool near(float got, float want) {
    return std::abs(got - want) < 1e-4F;
}

/**
 * The weight of the one target of a mesh in the body's slot.
 **/
float bend(const rig::Pose& pose, std::int32_t mesh) {
    return pose.slots[BODY].deforms.at(static_cast<std::uint32_t>(mesh)).at(0);
}

BOOST_AUTO_TEST_SUITE(mixer_rig_test)

/**
 * A walk on one layer and a hand swap on the next show the walk and the swapped hand.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_walks_with_a_swapped_hand_test) {
    const std::vector<rig::Clip> clips = { moving(LEG, 2.0F), showing(FIST) };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = 1.0F });
    mixer.play(1, { .clip = 1 });
    mixer.step(0.5F, clips);
    const rig::Pose pose = sampled(mixer, clips);
    BOOST_CHECK(near(pose.joints[LEG].translation.x, 1.0F));
    BOOST_CHECK_EQUAL(pose.slots[HAND].attachment, FIST);
}

/**
 * The clip fading in gives its attachment as soon as it starts, before any of its fade has passed.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_swaps_attachments_at_once_by_default_test) {
    const std::vector<rig::Clip> clips = { showing(FIST), showing(KNIFE), rig::Clip() };
    Mixer mixer;
    mixer.play(0, { .clip = 0 });
    BOOST_CHECK_EQUAL(hand(mixer, clips), FIST);
    mixer.play(0, { .clip = 1, .fade = 1.0F });
    BOOST_CHECK_EQUAL(hand(mixer, clips), KNIFE);
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(hand(mixer, clips), KNIFE);
    // a clip that keys no attachment shows the setup's
    mixer.play(0, { .clip = 2, .fade = 1.0F });
    BOOST_CHECK_EQUAL(hand(mixer, clips), OPEN);
}

/**
 * The clip fading out keeps its attachment until the fade reaches its threshold, and its draw order
 * until the fade reaches that one's.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_holds_its_choices_below_their_thresholds_test) {
    rig::Clip first = showing(FIST);
    first.order = ordered({ HAND, BODY }).order;
    rig::Clip second = showing(KNIFE);
    second.order = ordered({ BODY, HAND }).order;
    const std::vector<rig::Clip> clips = { first, second };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .attachmentThreshold = 0.5F, .drawOrderThreshold = 0.75F });
    mixer.play(0, { .clip = 1, .fade = 1.0F });

    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(hand(mixer, clips), FIST);
    BOOST_CHECK((sampled(mixer, clips).order == Order{ HAND, BODY }));
    mixer.step(0.25F, clips);
    BOOST_CHECK_EQUAL(hand(mixer, clips), KNIFE);
    BOOST_CHECK((sampled(mixer, clips).order == Order{ HAND, BODY }));
    mixer.step(0.25F, clips);
    BOOST_CHECK((sampled(mixer, clips).order == Order{ BODY, HAND }));
}

/**
 * The clip fading in gives its draw order at once by default.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_changes_draw_order_at_once_by_default_test) {
    const std::vector<rig::Clip> clips = { ordered({ HAND, BODY }), ordered({ BODY, HAND }) };
    Mixer mixer;
    mixer.play(0, { .clip = 0 });
    BOOST_CHECK((sampled(mixer, clips).order == Order{ HAND, BODY }));
    mixer.play(0, { .clip = 1, .fade = 1.0F });
    BOOST_CHECK((sampled(mixer, clips).order == Order{ BODY, HAND }));
}

/**
 * In a chain, the oldest entry that still holds gives the attachment, and it stops when any fade
 * above it reaches its threshold.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_chain_shows_the_oldest_attachment_held_test) {
    const std::vector<rig::Clip> clips = { showing(OPEN), showing(FIST), showing(KNIFE) };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .attachmentThreshold = 0.75F });
    mixer.play(0, { .clip = 1, .fade = 1.0F, .attachmentThreshold = 1.0F });
    mixer.step(0.5F, clips);
    mixer.play(0, { .clip = 2, .fade = 4.0F });
    BOOST_CHECK_EQUAL(hand(mixer, clips), OPEN);
    mixer.step(0.375F, clips);
    BOOST_CHECK_EQUAL(hand(mixer, clips), FIST);
}

/**
 * Joints, colours and deform weights are part way through a fade as its time is, and a colour a
 * clip does not key fades to the setup's.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_fade_mixes_its_numbers_test) {
    rig::Clip first = reddening(0.0F, 0.0F);
    first.joints = moving(LEG, 2.0F).joints;
    first.deforms = bent(BELLY, 1.0F).deforms;
    const std::vector<rig::Clip> clips = { first, moving(ARM, 4.0F) };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .begin = 1.0F, .end = 1.0F });
    mixer.play(0, { .clip = 1, .begin = 1.0F, .end = 1.0F, .fade = 1.0F });
    mixer.step(0.25F, clips);
    const rig::Pose pose = sampled(mixer, clips);
    BOOST_CHECK(near(pose.joints[LEG].translation.x, 1.5F));
    BOOST_CHECK(near(pose.joints[ARM].translation.x, 1.0F));
    BOOST_CHECK(near(pose.slots[BODY].colour.x, 0.25F));
    BOOST_CHECK(near(bend(pose, BELLY), 0.75F));
}

/**
 * Between two clips that bend different meshes of a slot, each mesh fades by its own clip, from or
 * to no bend.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_fades_each_mesh_a_slot_bends_test) {
    const std::vector<rig::Clip> clips = { bent(BELLY, 1.0F), bent(CLOAK, 1.0F) };
    Mixer mixer;
    mixer.play(0, { .clip = 0 });
    mixer.play(0, { .clip = 1, .fade = 1.0F });
    mixer.step(0.25F, clips);
    const rig::Pose early = sampled(mixer, clips);
    BOOST_CHECK(near(bend(early, BELLY), 0.75F));
    BOOST_CHECK(near(bend(early, CLOAK), 0.25F));
    mixer.step(0.5F, clips);
    const rig::Pose late = sampled(mixer, clips);
    BOOST_CHECK(near(bend(late, BELLY), 0.25F));
    BOOST_CHECK(near(bend(late, CLOAK), 0.75F));
}

/**
 * A layer that bends one mesh leaves the bend of another in the layer below, before and during a
 * fade.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_keeps_the_bend_below_a_fade_test) {
    const std::vector<rig::Clip> clips = { bent(BELLY, 0.5F), bent(CLOAK, 1.0F), rig::Clip() };
    Mixer mixer;
    mixer.play(0, { .clip = 0 });
    mixer.play(1, { .clip = 1 });
    BOOST_CHECK(near(bend(sampled(mixer, clips), BELLY), 0.5F));
    BOOST_CHECK(near(bend(sampled(mixer, clips), CLOAK), 1.0F));
    mixer.play(1, { .clip = 2, .fade = 1.0F });
    mixer.step(0.5F, clips);
    const rig::Pose pose = sampled(mixer, clips);
    BOOST_CHECK(near(bend(pose, BELLY), 0.5F));
    BOOST_CHECK(near(bend(pose, CLOAK), 0.5F));
}

/**
 * Two poses that bend different meshes of a slot mix as a fade does.
 **/
BOOST_AUTO_TEST_CASE(mixer_blended_rig_poses_mix_each_mesh_a_slot_bends_test) {
    const rig::Rig made = figure();
    rig::Pose from = rest(made);
    rig::Pose to = rest(made);
    sample(made, bent(BELLY, 1.0F), 0.0F, &from);
    sample(made, bent(CLOAK, 1.0F), 0.0F, &to);
    for (const float weight : { 0.25F, 0.75F }) {
        const rig::Pose mixed = blend(from, to, weight);
        BOOST_CHECK(near(bend(mixed, BELLY), 1.0F - weight));
        BOOST_CHECK(near(bend(mixed, CLOAK), weight));
    }
}

/**
 * A sequence's image follows its attachment's threshold, and what a joint inherits changes at once.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_sequence_holds_with_its_attachment_test) {
    rig::Clip first;
    first.sequences = { { .slot = BODY, .attachment = FLAME, .keys = { .times = { 0.0F }, .values = { { .image = 1 } } } } };
    first.inherits = { { .joint = ARM, .keys = { .times = { 0.0F }, .values = { rig::Joint::Inherit::NoScale } } } };
    rig::Clip second = first;
    second.sequences[0].keys.values[0].image = 2;
    second.inherits[0].keys.values[0] = rig::Joint::Inherit::OnlyTranslation;
    const std::vector<rig::Clip> clips = { first, second };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .attachmentThreshold = 0.5F });
    BOOST_CHECK((sampled(mixer, clips).joints[ARM].inherit == rig::Joint::Inherit::NoScale));
    mixer.play(0, { .clip = 1, .fade = 1.0F });
    BOOST_CHECK_EQUAL(sampled(mixer, clips).slots[BODY].image, 1U);
    BOOST_CHECK((sampled(mixer, clips).joints[ARM].inherit == rig::Joint::Inherit::OnlyTranslation));
    mixer.step(0.5F, clips);
    BOOST_CHECK_EQUAL(sampled(mixer, clips).slots[BODY].image, 2U);
}

/**
 * A mask weighs a slot as it weighs the joint the slot stands on. It does not weigh the draw order.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_mask_reaches_the_slots_on_its_joints_test) {
    rig::Clip clip = reddening(0.0F, 0.0F);
    clip.joints = { moving(LEG, 2.0F).joints[0], moving(ARM, 2.0F).joints[0] };
    clip.attachments = showing(FIST).attachments;
    clip.order = ordered({ HAND, BODY }).order;
    const std::vector<rig::Clip> clips = { clip };
    Mixer arm;
    arm.play(0, { .clip = 0, .begin = 1.0F, .end = 1.0F, .mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 0.0F, 0.5F }) });
    const rig::Pose armed = sampled(arm, clips);
    BOOST_CHECK_EQUAL(armed.joints[LEG].translation.x, 0.0F);
    BOOST_CHECK(near(armed.joints[ARM].translation.x, 1.0F));
    BOOST_CHECK_EQUAL(armed.slots[BODY].colour.x, 1.0F);
    BOOST_CHECK_EQUAL(armed.slots[HAND].attachment, FIST);
    BOOST_CHECK((armed.order == Order{ HAND, BODY }));

    // a joint past the mask's end is not moved
    Mixer leg;
    leg.play(0, { .clip = 0, .begin = 1.0F, .end = 1.0F, .mask = boost::make_shared<const Mixer::Mask>(Mixer::Mask{ 0.5F }) });
    const rig::Pose stepped = sampled(leg, clips);
    BOOST_CHECK(near(stepped.slots[BODY].colour.x, 0.5F));
    BOOST_CHECK_EQUAL(stepped.slots[HAND].attachment, OPEN);
}

/**
 * An entry at no weight changes nothing.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_entry_without_weight_shows_nothing_test) {
    rig::Clip clip = showing(FIST);
    clip.order = ordered({ HAND, BODY }).order;
    const std::vector<rig::Clip> clips = { clip };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .weight = 0.0F });
    BOOST_CHECK_EQUAL(hand(mixer, clips), OPEN);
    BOOST_CHECK((sampled(mixer, clips).order == Order{ BODY, HAND }));
}

/**
 * An additive clip adds how far it has gone from its own beginning. A turn past half a circle is
 * kept, a scale grows by its factor, and a colour is held at its limits.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_adds_a_clip_on_top_test) {
    using Path = rig::Clip::JointChannel::Path;
    rig::Clip walk = moving(LEG, 2.0F);
    walk.colours = reddening(0.5F, 0.5F).colours;
    walk.deforms = bent(BELLY, 0.5F).deforms;
    rig::Clip breath = moving(LEG, 1.0F);
    breath.joints[0].keys.values = { glm::vec2(3.0F, 0.0F), glm::vec2(4.0F, 0.0F) };
    breath.joints.push_back({ .joint = LEG, .path = Path::Rotation, .keys = { .times = { 0.0F, 1.0F }, .values = { glm::vec2(1.0F), glm::vec2(1.0F + glm::two_pi<float>()) } } });
    breath.joints.push_back({ .joint = LEG, .path = Path::Scale, .keys = { .times = { 0.0F, 1.0F }, .values = { glm::vec2(2.0F), glm::vec2(6.0F) } } });
    breath.colours = reddening(0.0F, 1.0F).colours;
    breath.deforms = { { .slot = BODY, .attachment = BELLY, .times = { 0.0F, 1.0F }, .weights = { 1.0F, 1.5F } } };
    const std::vector<rig::Clip> clips = { walk, breath };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = 1.0F });
    mixer.play(1, { .clip = 1, .end = 1.0F, .weight = 0.5F, .adds = true });
    // it has gone nowhere yet, so the walk shows alone
    const rig::Pose before = sampled(mixer, clips);
    BOOST_CHECK(near(before.joints[LEG].translation.x, 0.0F));
    BOOST_CHECK(near(before.slots[BODY].colour.x, 0.5F));

    mixer.step(1.0F, clips);
    const rig::Pose after = sampled(mixer, clips);
    BOOST_CHECK(near(after.joints[LEG].translation.x, 2.5F));
    BOOST_CHECK(near(after.joints[LEG].rotation, glm::pi<float>()));
    BOOST_CHECK(near(after.joints[LEG].scale.x, 2.0F));
    BOOST_CHECK(near(after.slots[BODY].colour.x, 1.0F));
    BOOST_CHECK(near(bend(after, BELLY), 0.75F));

    // at full weight the red would pass 1
    mixer.weight(1, 1.0F);
    BOOST_CHECK_EQUAL(sampled(mixer, clips).slots[BODY].colour.x, 1.0F);
}

/**
 * Drawn between two steps, a fade is part way and the thresholds still hold.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_is_drawn_between_steps_test) {
    rig::Clip first = moving(LEG, 2.0F);
    first.attachments = showing(FIST).attachments;
    const std::vector<rig::Clip> clips = { first, showing(KNIFE) };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .begin = 1.0F, .end = 1.0F, .attachmentThreshold = 0.5F });
    mixer.play(0, { .clip = 1, .fade = 1.0F });
    const Mixer before = mixer;
    mixer.step(0.75F, clips);
    const rig::Pose drawn = sampled(interpolate(before, mixer, 1.0F / 3.0F), clips);
    BOOST_CHECK(near(drawn.joints[LEG].translation.x, 1.5F));
    BOOST_CHECK_EQUAL(drawn.slots[HAND].attachment, FIST);
    BOOST_CHECK_EQUAL(hand(mixer, clips), KNIFE);
}

/**
 * A step given a rig's clips reports their events.
 **/
BOOST_AUTO_TEST_CASE(mixer_a_rig_reports_its_events_test) {
    rig::Clip clip = moving(LEG, 1.0F);
    clip.events = { { .time = 0.5F, .event = 3 } };
    const std::vector<rig::Clip> clips = { clip };
    Mixer mixer;
    mixer.play(0, { .clip = 0, .end = 1.0F });
    mixer.step(0.75F, clips);
    const Mixer::Notice& last = mixer.notices().back();
    BOOST_REQUIRE((last.kind == Mixer::Notice::Kind::Fired));
    BOOST_CHECK_EQUAL(last.at, 0.5F);
    BOOST_CHECK_EQUAL(last.event, 3U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
