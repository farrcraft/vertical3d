/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Slider.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace rig = v3d::animation::rig;
using rig::constraint::Slider;
using v3d::animation::constraint::Values;
using Order = std::vector<std::uint16_t>;
using Property = rig::constraint::Mapping::Property;

namespace {

constexpr std::uint16_t DIAL = 1;

// the slots
constexpr std::uint16_t CHEEK = 0;
constexpr std::uint16_t EYE = 1;
constexpr std::uint16_t MOUTH = 2;

// the attachments
constexpr std::uint16_t CHEEK_MESH = 0;
constexpr std::uint16_t OPEN_EYE = 1;
constexpr std::uint16_t SHUT_EYE = 2;
constexpr std::uint16_t LIPS = 3;

rig::attachment::Region region(std::vector<std::uint32_t> images) {
    rig::attachment::Region made;
    made.size = glm::vec2(1.0F);
    made.images.images = std::move(images);
    return made;
}

/**
 * A face with a cheek that one target bends up by 2, an eye that opens or shuts, and a mouth of two
 * images, and a dial apart from it.
 **/
rig::Rig face(float turned) {
    rig::Rig made;
    made.joints.resize(2);
    made.joints[DIAL].rotation = turned;
    made.images.resize(2);
    rig::attachment::Mesh cheek;
    cheek.vertices.positions = { glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 1.0F) };
    cheek.uvs = cheek.vertices.positions;
    cheek.triangles = { 0, 1, 2 };
    cheek.targets = { std::vector<glm::vec2>(3, glm::vec2(0.0F, 2.0F)) };
    cheek.images.images = { 0 };
    made.attachments = { cheek, region({ 0 }), region({ 0 }), region({ 0, 1 }) };
    made.slots.resize(3);
    made.slots[CHEEK].names = { "cheek" };
    made.slots[EYE].names = { "open", "shut" };
    made.slots[MOUTH].names = { "lips" };
    made.slots[MOUTH].colour = glm::vec4(0.3F, 0.7F, 0.1F, 0.9F);
    made.slots[CHEEK].dark = glm::vec3(0.0F);
    for (rig::Slot& slot : made.slots) {
        slot.attachment = 0;
    }
    made.skins.resize(1);
    made.skins[0].attachments = { { { CHEEK, std::uint16_t{ 0 } }, CHEEK_MESH }, { { EYE, std::uint16_t{ 0 } }, OPEN_EYE },
        { { EYE, std::uint16_t{ 1 } }, SHUT_EYE }, { { MOUTH, std::uint16_t{ 0 } }, LIPS } };
    return made;
}

/**
 * Two seconds in which the cheek bends from 0 to 1 and fades from white to a clear black, and gains
 * a dark colour. The eye shuts, the mouth changes its image and the cheek goes to the front at one
 * second.
 **/
rig::Clip turning() {
    using Colour = rig::Clip::ColourChannel::Path;
    rig::Clip clip;
    clip.name = "turn";
    clip.duration = 2.0F;
    clip.colours = {
        { .slot = CHEEK, .path = Colour::Colour, .keys = { .times = { 0.0F, 2.0F }, .values = { glm::vec4(1.0F), glm::vec4(0.0F) } } },
        { .slot = CHEEK, .path = Colour::Dark, .keys = { .times = { 0.0F, 2.0F }, .values = { glm::vec4(0.0F), glm::vec4(1.0F) } } }
    };
    clip.deforms = { { .slot = CHEEK, .attachment = CHEEK_MESH, .times = { 0.0F, 2.0F }, .weights = { 0.0F, 1.0F } } };
    clip.attachments = { { .slot = EYE, .keys = { .times = { 0.0F, 1.0F }, .values = { 0, 1 } } } };
    clip.sequences = { { .slot = MOUTH, .attachment = LIPS, .keys = { .times = { 0.0F, 1.0F }, .values = { { .image = 0 }, { .image = 1 } } } } };
    clip.order = { .times = { 0.0F, 1.0F }, .values = { {}, { EYE, MOUTH, CHEEK } } };
    return clip;
}

Slider::Settings at(float time) {
    return { .name = "turn", .clip = boost::make_shared<rig::Clip>(turning()), .time = time };
}

rig::Solved solved(rig::Rig made, const Slider::Settings& settings) {
    made.constraints = { boost::make_shared<Slider>(settings) };
    rig::Solved out;
    rig::solve(made, rig::rest(made), 0, &out);
    return out;
}

std::vector<rig::Part> drawn(const rig::Solved& pose) {
    std::vector<rig::Part> parts;
    rig::parts(face(0.0F), pose, 0, &parts);
    BOOST_REQUIRE_EQUAL(parts.size(), 3U);
    return parts;
}

BOOST_AUTO_TEST_SUITE(constraint_rig_slider_slots_suite)

BOOST_AUTO_TEST_CASE(a_joints_turn_bends_swaps_fades_and_reorders_a_faces_parts) {
    for (const float turned : { 0.0F, 0.25F, 0.75F, 1.0F }) {
        BOOST_TEST_CONTEXT("turned " << turned) {
            Slider::Settings settings = at(0.0F);
            settings.source = Slider::Source{ .joint = DIAL, .property = Property::Rotation };
            const std::vector<rig::Part> parts = drawn(solved(face(turned), settings));
            const bool late = turned > 0.5F;
            const std::size_t first = late ? 2 : 0;
            const rig::Part& cheek = parts[first];
            BOOST_REQUIRE_EQUAL(cheek.slot, CHEEK);
            BOOST_CHECK_SMALL(cheek.positions[0].y - (2.0F * turned), 1e-5F);
            BOOST_CHECK_SMALL(cheek.colour.a - (1.0F - turned), 1e-5F);
            BOOST_CHECK_SMALL(cheek.dark.value_or(glm::vec3(-1.0F)).r - turned, 1e-5F);
            const rig::Part& eye = parts[late ? 0 : 1];
            BOOST_REQUIRE_EQUAL(eye.slot, EYE);
            BOOST_CHECK_EQUAL(eye.attachment, late ? SHUT_EYE : OPEN_EYE);
            BOOST_CHECK_EQUAL(parts[late ? 1 : 2].image, late ? 1U : 0U);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_slider_at_half_weight_mixes_what_can_be_mixed_and_sets_the_rest) {
    Slider::Settings settings = at(2.0F);
    settings.weight = 0.5F;
    const rig::Solved pose = solved(face(0.0F), settings);
    const rig::Pose::Slot& cheek = pose.pose().slots[CHEEK];
    BOOST_CHECK_CLOSE(cheek.colour.a, 0.5F, 1e-3F);
    BOOST_CHECK_CLOSE(cheek.dark.g, 0.5F, 1e-3F);
    BOOST_REQUIRE_EQUAL(cheek.deforms.at(CHEEK_MESH).size(), 1U);
    BOOST_CHECK_CLOSE(cheek.deforms.at(CHEEK_MESH)[0], 0.5F, 1e-3F);
    BOOST_CHECK_EQUAL(pose.pose().slots[EYE].attachment, 1);
    BOOST_CHECK_EQUAL(pose.pose().slots[MOUTH].image, 1U);
    BOOST_CHECK(pose.pose().order == Order({ EYE, MOUTH, CHEEK }));
}

BOOST_AUTO_TEST_CASE(an_additive_slider_adds_a_colours_and_a_deforms_change) {
    rig::Rig made = face(0.0F);
    Slider::Settings settings = at(1.5F);
    settings.add = true;
    settings.reference = 0.5F;
    settings.weight = 0.5F;
    made.constraints = { boost::make_shared<Slider>(settings) };
    rig::Pose pose = rig::rest(made);
    pose.slots[CHEEK].colour = glm::vec4(0.8F);
    pose.slots[CHEEK].deforms = { { CHEEK_MESH, { 2.0F } } };
    rig::Solved out;
    rig::solve(made, pose, 0, &out);
    // half of the change from a quarter of the way to three quarters
    BOOST_CHECK_CLOSE(out.pose().slots[CHEEK].colour.r, 0.55F, 1e-3F);
    BOOST_REQUIRE_EQUAL(out.pose().slots[CHEEK].deforms.at(CHEEK_MESH).size(), 1U);
    BOOST_CHECK_CLOSE(out.pose().slots[CHEEK].deforms.at(CHEEK_MESH)[0], 2.25F, 1e-3F);
    BOOST_CHECK_EQUAL(out.pose().slots[EYE].attachment, 1);
    BOOST_CHECK(out.pose().order == Order({ EYE, MOUTH, CHEEK }));

    // solving changes only the solved pose, so it gives the same again
    BOOST_CHECK_EQUAL(pose.slots[CHEEK].deforms.at(CHEEK_MESH)[0], 2.0F);
    BOOST_CHECK_EQUAL(pose.slots[EYE].attachment, 0);
    const rig::Pose once = out.pose();
    rig::solve(made, pose, 0, &out);
    BOOST_CHECK(out.pose().slots[CHEEK].colour == once.slots[CHEEK].colour);
    BOOST_CHECK(out.pose().slots[CHEEK].deforms == once.slots[CHEEK].deforms);
}

BOOST_AUTO_TEST_CASE(a_slider_that_bends_another_mesh_of_a_slot_leaves_the_first_bent) {
    rig::Rig made = face(0.0F);
    const std::uint32_t other = static_cast<std::uint32_t>(made.attachments.size());
    made.attachments.push_back(made.attachments[CHEEK_MESH]);
    made.skins.resize(2);
    made.skins[1].attachments = { { { CHEEK, std::uint16_t{ 0 } }, other } };
    rig::Clip clip;
    clip.deforms = { { .slot = CHEEK, .attachment = other, .times = { 0.0F }, .weights = { 1.0F } } };
    made.constraints = { boost::make_shared<Slider>(Slider::Settings{ .name = "bend", .clip = boost::make_shared<rig::Clip>(clip), .weight = 0.5F }) };
    rig::Pose pose = rig::rest(made);
    rig::sample(made, turning(), 0.5F, &pose);
    rig::Solved out;
    rig::solve(made, pose, 0, &out);
    const auto raised = [&made, &out](std::size_t skin) {
        std::vector<rig::Part> parts;
        rig::parts(made, out, skin, &parts);
        BOOST_REQUIRE(!parts.empty());
        return parts[0].positions[0].y;
    };
    // the clip has the first a quarter bent, and the slider half bends the other
    BOOST_CHECK_CLOSE(raised(0), 0.5F, 1e-3F);
    BOOST_CHECK_CLOSE(raised(1), 1.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_slider_leaves_what_its_clip_does_not_key) {
    Slider::Settings settings = at(2.0F);
    settings.weight = 0.3F;
    const glm::vec4 lips = face(0.0F).slots[MOUTH].colour;
    BOOST_CHECK(solved(face(0.0F), settings).pose().slots[MOUTH].colour == lips);
    BOOST_CHECK(Slider(settings).constraint().writes.empty());

    settings.weight = 0.0F;
    const rig::Solved off = solved(face(0.0F), settings);
    BOOST_CHECK(off.pose().slots[CHEEK].colour == glm::vec4(1.0F));
    BOOST_CHECK_EQUAL(off.pose().slots[EYE].attachment, 0);
    BOOST_CHECK(off.pose().order == Order({ CHEEK, EYE, MOUTH }));

    // a slot the rig lacks is skipped
    rig::Clip lost;
    lost.attachments = { { .slot = 9, .keys = { .times = { 0.0F }, .values = { 0 } } } };
    BOOST_CHECK_EQUAL(solved(face(0.0F), { .name = "lost", .clip = boost::make_shared<rig::Clip>(lost) }).pose().slots.size(), 3U);
}

BOOST_AUTO_TEST_CASE(a_figure_without_a_slider_draws_as_its_pose_does) {
    const rig::Rig made = face(0.0F);
    rig::Pose pose = rig::rest(made);
    rig::sample(made, turning(), 1.5F, &pose);
    rig::Solved out;
    rig::solve(made, pose, 0, &out);
    const std::vector<rig::Part> after = drawn(out);
    std::vector<rig::Part> before;
    rig::parts(made, pose, 0, &before);
    BOOST_REQUIRE_EQUAL(before.size(), after.size());
    for (std::size_t part = 0; part < before.size(); part++) {
        BOOST_CHECK_EQUAL(after[part].slot, before[part].slot);
        BOOST_CHECK_EQUAL(after[part].attachment, before[part].attachment);
        BOOST_CHECK_EQUAL(after[part].image, before[part].image);
        BOOST_CHECK(after[part].positions == before[part].positions);
        BOOST_CHECK(after[part].colour == before[part].colour);
    }
}

BOOST_AUTO_TEST_CASE(a_slider_steers_the_constraints_listed_after_it) {
    rig::Clip steering;
    steering.duration = 2.0F;
    steering.constraints.numbers = { { .constraint = 1, .index = Slider::TIME, .times = { 0.0F, 2.0F }, .values = { 0.0F, 2.0F } } };
    steering.constraints.switches = { { .constraint = 1, .index = Values::ON, .times = { 0.0F }, .values = { true } } };
    rig::Rig made = face(0.0F);
    Slider::Settings turn = at(0.0F);
    turn.on = false;
    const Slider::Settings steer{ .name = "steer", .clip = boost::make_shared<rig::Clip>(steering), .weight = 0.5F, .time = 1.0F };
    made.constraints = { boost::make_shared<Slider>(steer), boost::make_shared<Slider>(turn) };
    rig::Solved out;
    // the values a pose lacks are the ones the constraint is set up with
    rig::Pose bare = rig::rest(made);
    bare.constraints.clear();
    for (const rig::Pose& pose : { rig::rest(made), bare }) {
        rig::solve(made, pose, 0, &out);
        BOOST_CHECK_CLOSE(out.pose().slots[CHEEK].colour.a, 0.75F, 1e-3F);
    }

    // one listed before it has solved already
    steering.constraints.numbers[0].constraint = 0;
    steering.constraints.switches[0].constraint = 0;
    Slider::Settings late = steer;
    late.clip = boost::make_shared<rig::Clip>(steering);
    made.constraints = { boost::make_shared<Slider>(turn), boost::make_shared<Slider>(late) };
    rig::solve(made, rig::rest(made), 0, &out);
    BOOST_CHECK_EQUAL(out.pose().slots[CHEEK].colour.a, 1.0F);
}

BOOST_AUTO_TEST_CASE(a_path_a_slider_shows_is_followed_and_outlined) {
    rig::Rig made;
    made.joints.resize(2);
    rig::attachment::Path line;
    line.vertices.positions = { glm::vec2(5.0F, 3.0F), glm::vec2(5.0F, 3.0F), glm::vec2(7.0F, 3.0F), glm::vec2(9.0F, 3.0F), glm::vec2(11.0F, 3.0F),
        glm::vec2(11.0F, 3.0F) };
    made.attachments = { rig::attachment::Point{}, line };
    made.slots.resize(1);
    made.slots[0].names = { "point", "line" };
    made.slots[0].attachment = 0;
    made.skins.resize(1);
    made.skins[0].attachments = { { { std::uint16_t{ 0 }, std::uint16_t{ 0 } }, 0U }, { { std::uint16_t{ 0 }, std::uint16_t{ 1 } }, 1U } };
    rig::Clip clip;
    clip.attachments = { { .slot = 0, .keys = { .times = { 0.0F }, .values = { 1 } } } };
    const auto slider = boost::make_shared<Slider>(Slider::Settings{ .name = "show", .clip = boost::make_shared<rig::Clip>(clip) });
    const auto path = boost::make_shared<rig::constraint::Path>(made, rig::constraint::Path::Settings{ .name = "along", .joints = { 1 }, .slot = 0 });
    rig::Solved out;
    made.constraints = { slider, path };
    rig::solve(made, rig::rest(made), 0, &out);
    BOOST_CHECK_CLOSE(out.local(1).translation.x, 5.0F, 1e-3F);
    BOOST_CHECK_CLOSE(out.local(1).translation.y, 3.0F, 1e-3F);
    BOOST_CHECK_EQUAL(rig::outline(made, out, 0, 0).value_or(rig::Outline{}).positions.size(), 6U);

    made.constraints = { path, slider };
    rig::solve(made, rig::rest(made), 0, &out);
    BOOST_CHECK(out.local(1).translation == glm::vec2(0.0F));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
