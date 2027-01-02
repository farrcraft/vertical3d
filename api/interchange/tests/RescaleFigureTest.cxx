/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Springs.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/constraint/ChainIk.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/interchange/Rescale.h>
#include <api/interchange/Scene.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/figure/Rescale.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace rig = v3d::animation::rig;
using v3d::animation::Springs;
using v3d::animation::constraint::Keys;
using v3d::animation::constraint::Layout;
using v3d::interchange::figure::Figure;

constexpr float FACTOR = 100.0F;

// how far a place may be from where it should, in the units before scaling
constexpr float CLOSE = 1e-4F;

constexpr std::uint16_t ARM = 1;
constexpr std::uint16_t HAND = 2;
constexpr std::uint16_t TARGET = 3;

constexpr std::uint16_t BOX_SLOT = 2;
constexpr std::uint16_t POINT_SLOT = 3;
constexpr std::uint16_t PATH_SLOT = 4;

/** The figure's joints, parts and outlines as it plays, with its springs. **/
struct Played final {
    explicit Played(const Figure& from) : figure(from) {
    }

    void step(float time) {
        rig::Pose pose = rig::rest(figure.rig);
        rig::sample(figure.rig, figure.clips[0], time, &pose);
        rig::step(figure.rig, pose, 0, { .seconds = 0.1F }, &springs, &solved);
        rig::parts(figure.rig, solved, 0, &parts);
    }

    const Figure& figure;
    Springs springs;
    rig::Solved solved;
    std::vector<rig::Part> parts;
};

rig::Clip::JointChannel moving(std::uint16_t joint, const std::vector<glm::vec2>& places) {
    return { .joint = joint, .path = rig::Clip::JointChannel::Path::Translation, .keys = { .times = { 0.0F, 1.0F }, .values = places } };
}

/** One number of the figure's constraint, keyed from one value to another. **/
Keys::Number keyed(std::size_t number, float from, float to) {
    return { .constraint = 0, .index = static_cast<std::uint16_t>(number), .times = { 0.0F, 1.0F }, .values = { from, to } };
}

/**
 * An arm of two joints beside a joint it can follow, with an attachment of each kind. Its clip
 * moves the arm and the target, and bends the mesh.
 **/
Figure limb() {
    Figure made;
    rig::Rig& held = made.rig;
    held.joints = { { .name = "root", .translation = glm::vec2(0.1F, 0.2F), .rotation = 0.3F },
        { .name = "arm", .parent = 0, .translation = glm::vec2(0.5F, 0.0F), .length = 0.4F },
        { .name = "hand", .parent = ARM, .translation = glm::vec2(0.4F, 0.0F), .rotation = 0.4F, .length = 0.3F },
        { .name = "target", .parent = 0, .translation = glm::vec2(0.9F, 0.3F), .length = 0.2F } };
    held.images = { { .texture = "atlas" } };

    rig::attachment::Mesh mesh;
    mesh.vertices.positions = { { 0.0F, 0.0F }, { 0.8F, -0.1F }, { 0.8F, 0.1F } };
    mesh.vertices.influences = { { { .joint = ARM, .weight = 1.0F } }, { { .joint = ARM, .weight = 0.5F }, { .joint = HAND, .weight = 0.5F } },
        { { .joint = HAND, .weight = 1.0F } } };
    glm::mat3 bind(1.0F);
    bind[2] = glm::vec3(-0.4F, 0.05F, 1.0F);
    mesh.vertices.binds = { { .joint = ARM }, { .joint = HAND, .matrix = bind } };
    mesh.uvs = { { 0.0F, 0.0F }, { 1.0F, 1.0F }, { 1.0F, 0.0F } };
    mesh.triangles = { 0, 1, 2 };
    mesh.targets = { { { 0.1F, 0.0F }, { 0.0F, 0.2F }, { 0.0F, 0.0F } } };
    mesh.images = { .images = { 0 } };

    const rig::attachment::Vertices curve{ .positions = { { -0.2F, 0.5F }, { 0.0F, 0.5F }, { 0.3F, 0.8F }, { 0.9F, 0.8F }, { 1.2F, 0.4F }, { 1.4F, 0.4F } },
        .influences = {}, .binds = {} };
    held.attachments = { rig::attachment::Region{ .translation = glm::vec2(0.1F, 0.05F), .size = glm::vec2(0.2F, 0.1F), .images = { .images = { 0 } } }, mesh,
        rig::attachment::BoundingBox{ .vertices = { .positions = { { 0.0F, 0.0F }, { 0.2F, 0.0F }, { 0.0F, 0.2F } }, .influences = {}, .binds = {} } },
        rig::attachment::Point{ .translation = glm::vec2(0.15F, 0.0F), .rotation = 0.2F },
        rig::attachment::Path{ .vertices = curve, .lengths = { 1.5F }, .closed = false, .constantSpeed = true } };
    held.skins.resize(1);
    const std::vector<std::uint16_t> joints{ HAND, ARM, ARM, HAND, 0 };
    for (std::size_t slot = 0; slot < joints.size(); slot++) {
        held.slots.push_back({ .name = "slot", .joint = joints[slot], .names = { "shown" }, .attachment = 0, .dark = std::nullopt });
        held.skins[0].attachments[{ static_cast<std::uint16_t>(slot), std::uint16_t{ 0 } }] = static_cast<std::uint32_t>(slot);
    }

    rig::Clip clip;
    clip.name = "wave";
    clip.duration = 1.0F;
    clip.joints = { moving(ARM, { { 0.5F, 0.0F }, { 0.6F, 0.3F } }), moving(TARGET, { { 0.9F, 0.3F }, { 0.4F, 0.6F } }) };
    clip.deforms = { { .slot = 1, .attachment = 1, .times = { 0.0F, 1.0F }, .weights = { 0.0F, 1.0F } } };
    made.clips = { clip };
    return made;
}

void near(const std::vector<glm::vec2>& scaled, const std::vector<glm::vec2>& plain, const std::string& what) {
    BOOST_REQUIRE_EQUAL(scaled.size(), plain.size());
    for (std::size_t at = 0; at < scaled.size(); at++) {
        BOOST_TEST(glm::distance(scaled[at] / FACTOR, plain[at]) < CLOSE, what << " is at " << scaled[at].x << ", " << scaled[at].y
            << " rather than the scaled " << plain[at].x << ", " << plain[at].y);
    }
}

/**
 * Check that a scaled figure plays as the figure does, a hundred times as large.
 *
 * @param joint one the figure's constraint moves from where the clip puts it
 **/
void scalesWhole(const Figure& figure, std::uint16_t joint) {
    Figure large = figure;
    v3d::interchange::figure::rescale(&large, FACTOR);
    Played plain(figure);
    Played scaled(large);
    bool moved = figure.rig.constraints.empty();
    for (int step = 0; step <= 10; step++) {
        const float time = static_cast<float>(step) / 10.0F;
        plain.step(time);
        scaled.step(time);
        for (std::size_t each = 0; each < figure.rig.joints.size(); each++) {
            const glm::mat3& at = plain.solved.world(each);
            const glm::mat3& large_ = scaled.solved.world(each);
            BOOST_TEST(glm::distance(large_[0], at[0]) < CLOSE, "joint " << each << " turns another way at " << time);
            BOOST_TEST(glm::distance(large_[1], at[1]) < CLOSE, "joint " << each << " is sheared another way at " << time);
            near({ glm::vec2(large_[2]) }, { glm::vec2(at[2]) }, "joint " + std::to_string(each));
        }
        BOOST_REQUIRE_EQUAL(scaled.parts.size(), plain.parts.size());
        BOOST_REQUIRE_EQUAL(plain.parts.size(), 2U);
        for (std::size_t part = 0; part < plain.parts.size(); part++) {
            near(scaled.parts[part].positions, plain.parts[part].positions, "part " + std::to_string(part));
        }
        for (const std::uint16_t slot : { BOX_SLOT, POINT_SLOT, PATH_SLOT }) {
            near(rig::outline(large.rig, scaled.solved, 0, slot).value_or(rig::Outline{}).positions,
                rig::outline(figure.rig, plain.solved, 0, slot).value_or(rig::Outline{}).positions, "slot " + std::to_string(slot));
        }
        rig::Pose unposed = rig::rest(figure.rig);
        rig::sample(figure.rig, figure.clips[0], time, &unposed);
        rig::Solved free;
        free.start(figure.rig, unposed);
        const glm::mat3& from = free.world(joint);
        const glm::mat3& to = plain.solved.world(joint);
        moved = moved || glm::distance(from[0], to[0]) + glm::distance(from[2], to[2]) > 0.01F;
    }
    BOOST_TEST(moved, "the constraint moves nothing, so the case shows nothing");
}

BOOST_AUTO_TEST_SUITE(rescale_figure_test)

/**
 * A figure with no constraint, every kind of attachment and a keyed translation. Its angles, its
 * curves' lengths and its uvs are as they should be too.
 **/
BOOST_AUTO_TEST_CASE(a_figure_is_scaled_whole) {
    const Figure figure = limb();
    scalesWhole(figure, 0);

    v3d::interchange::Scene scene;
    scene.figures = { figure };
    v3d::interchange::rescale(&scene, FACTOR);
    const rig::Rig& held = scene.figures[0].rig;
    BOOST_CHECK_CLOSE(held.joints[ARM].length, 40.0F, 1e-3F);
    BOOST_CHECK_CLOSE(std::get<rig::attachment::Path>(held.attachments[PATH_SLOT]).lengths[0], 150.0F, 1e-3F);
    BOOST_CHECK(std::get<rig::attachment::Mesh>(held.attachments[1]).uvs == std::get<rig::attachment::Mesh>(figure.rig.attachments[1]).uvs);
    BOOST_CHECK_EQUAL(held.joints[HAND].rotation, 0.4F);
}

BOOST_AUTO_TEST_CASE(a_chain_still_reaches) {
    Figure figure = limb();
    figure.rig.constraints = { boost::make_shared<const rig::constraint::Ik>(
        rig::constraint::Ik::Settings{ .first = ARM, .second = HAND, .target = TARGET, .length = 0.3F, .softness = 0.2F }) };
    scalesWhole(figure, HAND);
    figure.rig.constraints = { boost::make_shared<const rig::constraint::Ik>(
        rig::constraint::Ik::Settings{ .first = HAND, .target = TARGET, .length = 0.3F, .stretch = true }) };
    scalesWhole(figure, HAND);
    figure.rig.constraints = { boost::make_shared<const rig::constraint::ChainIk>(
        rig::constraint::ChainIk::Settings{ .joints = { ARM, HAND }, .target = TARGET, .length = 0.3F }) };
    scalesWhole(figure, HAND);
}

BOOST_AUTO_TEST_CASE(a_follower_keeps_its_offset) {
    using rig::constraint::Transform;
    for (const bool add : { false, true }) {
        Figure figure = limb();
        rig::Solved rest;
        rest.start(figure.rig, rig::rest(figure.rig));
        Transform::Settings settings{ .joints = { HAND }, .target = TARGET, .offset = { .translation = glm::vec2(0.2F, 0.1F) }, .add = add };
        settings.rest = Transform::placeOf(rest, TARGET, settings.from);
        figure.rig.constraints = { boost::make_shared<const Transform>(settings) };
        // the offset is keyed along y, and the weight of the rotation is no length
        figure.clips[0].constraints.numbers = { keyed(Transform::OFFSET_TRANSLATION + 1, 0.1F, 0.5F), keyed(Transform::ROTATION, 1.0F, 0.5F) };
        scalesWhole(figure, HAND);
    }
}

/** Only the range of a property that is a length is scaled. **/
BOOST_AUTO_TEST_CASE(a_mapping_scales_the_ranges_that_are_lengths) {
    using rig::constraint::Mapping;
    using Property = Mapping::Property;
    const auto mapped = [](Property from, Property to, float outputEnd) {
        Figure figure = limb();
        figure.rig.constraints = { boost::make_shared<const Mapping>(Mapping::Settings{
            .source = TARGET, .from = from, .joint = HAND, .to = to, .inputStart = 0.2F, .inputEnd = 0.8F, .outputStart = 0.1F, .outputEnd = outputEnd }) };
        figure.clips[0].constraints.numbers = { keyed(Mapping::INPUT_END, 0.8F, 1.2F), keyed(Mapping::OUTPUT_START, 0.1F, 0.3F) };
        return figure;
    };
    scalesWhole(mapped(Property::TranslationX, Property::Rotation, 1.5F), HAND);
    scalesWhole(mapped(Property::TranslationY, Property::TranslationX, 0.9F), HAND);
    scalesWhole(mapped(Property::ScaleX, Property::TranslationY, 0.9F), HAND);
}

/** A distance along a path is a length or a share of the path. **/
BOOST_AUTO_TEST_CASE(a_path_scales_the_distances_that_are_lengths) {
    using rig::constraint::Path;
    for (const Layout::Measure measure : { Layout::Measure::Length, Layout::Measure::Fraction }) {
        Figure figure = limb();
        figure.rig.constraints = { boost::make_shared<const Path>(figure.rig, Path::Settings{ .joints = { ARM, HAND }, .slot = PATH_SLOT,
            .layout = { .position = measure, .spacing = measure, .turn = Layout::Turn::Tangent }, .position = 0.1F, .spacing = 0.2F }) };
        figure.clips[0].constraints.numbers = { keyed(Path::POSITION, 0.1F, 0.6F), keyed(Path::SPACING, 0.2F, 0.3F) };
        scalesWhole(figure, HAND);
    }
}

BOOST_AUTO_TEST_CASE(a_spring_swings_as_it_did) {
    using rig::constraint::Physics;
    Figure figure = limb();
    figure.rig.constraints = { boost::make_shared<const Physics>(Physics::Settings{ .joint = HAND,
        .tuning = { .strength = 60.0F, .damping = 3.0F, .wind = 1.0F, .gravity = 6.0F, .limit = 0.5F }, .translation = glm::vec2(1.0F), .scale = 0.5F }) };
    figure.clips[0].constraints.numbers = { keyed(Physics::WIND, 1.0F, 5.0F), keyed(Physics::STRENGTH, 60.0F, 80.0F) };
    scalesWhole(figure, HAND);
}

/** A slider's clip is its own, and keys other constraints as the figure's clips do. **/
BOOST_AUTO_TEST_CASE(a_slider_slides_through_a_scaled_clip) {
    using rig::constraint::Mapping;
    using rig::constraint::Slider;
    using rig::constraint::Transform;
    for (const Mapping::Property property : { Mapping::Property::TranslationX, Mapping::Property::Rotation }) {
        Figure figure = limb();
        rig::Clip slid;
        slid.duration = 1.0F;
        slid.joints = { moving(HAND, { { 0.4F, 0.0F }, { 0.7F, 0.5F } }) };
        slid.constraints.numbers = { { .constraint = 1, .index = Transform::OFFSET_TRANSLATION, .times = { 0.0F, 1.0F }, .values = { 0.0F, 0.4F } } };
        figure.rig.constraints = { boost::make_shared<const Slider>(Slider::Settings{ .clip = boost::make_shared<const rig::Clip>(slid),
                                       .source = Slider::Source{ .joint = TARGET, .property = property }, .inputStart = -0.2F, .inputEnd = 1.1F }),
            boost::make_shared<const Transform>(Transform::Settings{ .joints = { ARM }, .target = TARGET }) };
        figure.clips[0].constraints.numbers = { keyed(Slider::INPUT_END, 1.1F, 1.4F) };
        scalesWhole(figure, HAND);
        scalesWhole(figure, ARM);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
