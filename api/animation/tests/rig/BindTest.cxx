/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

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
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;

namespace {

constexpr float QUARTER = glm::half_pi<float>();

constexpr std::uint16_t UPPER = 0;
constexpr std::uint16_t LOWER = 1;

using Vertices = rig::attachment::Vertices;

/**
 * How a pose turns the two bones and scales the upper.
 **/
struct Stand final {
    float upper{ 0.0F };
    float lower{ 0.0F };
    glm::vec2 scale{ 1.0F };
};

/**
 * Two bones along +x, the lower two along from the upper, and one slot on the upper that shows
 * an attachment.
 **/
rig::Rig limb(const rig::Attachment& shown) {
    rig::Rig made;
    rig::Joint upper;
    upper.name = "upper";
    rig::Joint lower;
    lower.name = "lower";
    lower.parent = UPPER;
    lower.translation = glm::vec2(2.0F, 0.0F);
    made.joints = { upper, lower };
    rig::Slot slot;
    slot.name = "sleeve";
    slot.joint = UPPER;
    slot.names = { "sleeve" };
    slot.attachment = 0;
    made.slots = { slot };
    made.images = { rig::Image{ .texture = "limb", .min = glm::vec2(0.0F), .max = glm::vec2(1.0F) } };
    made.attachments = { shown };
    rig::Skin skin;
    skin.attachments = { { { 0, 0 }, 0 } };
    made.skins = { skin };
    return made;
}

/**
 * Three points weighted to the upper bone, to the lower, and half to each.
 **/
Vertices sleeve() {
    Vertices points;
    points.positions = { glm::vec2(1.0F, 0.5F), glm::vec2(2.0F, 1.0F), glm::vec2(1.5F, 0.25F) };
    points.influences = { { { UPPER, 1.0F } }, { { LOWER, 1.0F } }, { { UPPER, 0.5F }, { LOWER, 0.5F } } };
    return points;
}

rig::attachment::Mesh meshOf(const Vertices& points) {
    rig::attachment::Mesh mesh;
    mesh.vertices = points;
    mesh.uvs = { glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(1.0F) };
    mesh.triangles = { 0, 1, 2 };
    mesh.images.images = { 0 };
    return mesh;
}

rig::Pose posed(const rig::Rig& made, const Stand& stand) {
    rig::Pose pose = rig::rest(made);
    pose.joints[UPPER].rotation = stand.upper;
    pose.joints[UPPER].scale = stand.scale;
    pose.joints[LOWER].rotation = stand.lower;
    return pose;
}

std::vector<glm::mat3> placed(const rig::Rig& made, const Stand& stand) {
    std::vector<glm::mat3> joints;
    rig::world(made, posed(made, stand), &joints);
    return joints;
}

/**
 * Bind the points where they stand to the bones as a pose has them.
 **/
std::vector<Vertices::Bind> boundAt(const Stand& stand) {
    const std::vector<glm::mat3> joints = placed(limb({}), stand);
    return { { .joint = UPPER, .matrix = glm::inverse(joints[UPPER]) }, { .joint = LOWER, .matrix = glm::inverse(joints[LOWER]) } };
}

std::vector<glm::vec2> drawn(const rig::Rig& made, const Stand& stand) {
    std::vector<rig::Part> parts;
    rig::parts(made, posed(made, stand), 0, &parts);
    return parts.empty() ? std::vector<glm::vec2>() : parts[0].positions;
}

void same(const std::vector<glm::vec2>& found, const std::vector<glm::vec2>& expected) {
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (std::size_t point = 0; point < found.size(); point++) {
        BOOST_TEST(glm::distance(found[point], expected[point]) < 1e-4F, "point " << point << " is at " << found[point].x << ", " << found[point].y
            << " rather than " << expected[point].x << ", " << expected[point].y);
    }
}

BOOST_AUTO_TEST_SUITE(rig_bind_test)

BOOST_AUTO_TEST_CASE(points_bound_away_from_the_setup_pose_follow_their_joints_from_the_bind) {
    Vertices points = sleeve();
    points.positions[2] = glm::vec2(2.0F, 1.0F);
    points.binds = boundAt({ .lower = QUARTER });
    const rig::Rig made = limb(meshOf(points));
    // at the bind each point is where it was bound
    same(drawn(made, { .lower = QUARTER }), points.positions);
    // the second point is one along the lower bone, which lies along +x at the setup pose. The
    // third is halfway between there and where the upper bone holds it
    same(drawn(made, {}), { glm::vec2(1.0F, 0.5F), glm::vec2(3.0F, 0.0F), glm::vec2(2.5F, 0.5F) });
    same(drawn(made, { .lower = -QUARTER }), { glm::vec2(1.0F, 0.5F), glm::vec2(2.0F, -1.0F), glm::vec2(2.0F, 0.0F) });
}

BOOST_AUTO_TEST_CASE(points_with_binds_stand_where_gltf_skins_them) {
    const std::vector<Stand> stands{ {}, { .upper = 1.0F, .lower = 0.4F }, { .upper = -2.5F, .lower = 2.0F, .scale = glm::vec2(1.5F, 0.5F) },
        { .upper = 0.3F, .lower = -3.0F, .scale = glm::vec2(-1.0F, 1.0F) } };
    for (const Stand& bind : stands) {
        Vertices points = sleeve();
        points.binds = boundAt(bind);
        const rig::Rig made = limb(meshOf(points));
        for (const Stand& stand : stands) {
            // each joint's matrix times its inverse bind, by weight
            const std::vector<glm::mat3> now = placed(made, stand);
            const std::vector<glm::mat3> then = placed(made, bind);
            std::vector<glm::vec2> expected;
            for (std::size_t point = 0; point < points.positions.size(); point++) {
                glm::mat3 skin(0.0F);
                for (const Vertices::Influence& influence : points.influences[point]) {
                    skin += influence.weight * (now[influence.joint] * glm::inverse(then[influence.joint]));
                }
                expected.emplace_back(skin * glm::vec3(points.positions[point], 1.0F));
            }
            same(drawn(made, stand), expected);
        }
    }
}

BOOST_AUTO_TEST_CASE(points_bound_at_the_setup_pose_move_as_points_with_no_binds_do) {
    Vertices points = sleeve();
    const rig::Rig plain = limb(meshOf(points));
    points.binds = boundAt({});
    const rig::Rig bound = limb(meshOf(points));
    // and a joint with no bind of its own is bound at the setup pose
    points.binds.pop_back();
    const rig::Rig partly = limb(meshOf(points));
    const Stand stand{ .upper = 0.7F, .lower = -1.2F, .scale = glm::vec2(1.0F, 2.0F) };
    same(drawn(bound, stand), drawn(plain, stand));
    same(drawn(partly, stand), drawn(plain, stand));
}

/**
 * The slot stands on the upper bone, so a point that nothing weighs follows it.
 **/
BOOST_AUTO_TEST_CASE(a_point_without_weight_in_a_weighted_mesh_moves_with_the_slots_joint) {
    const Stand stand{ .upper = 0.7F, .lower = -1.2F, .scale = glm::vec2(1.0F, 2.0F) };
    Vertices points = sleeve();
    for (const std::vector<Vertices::Bind>& binds : { std::vector<Vertices::Bind>(), boundAt({ .upper = 0.4F, .lower = QUARTER }) }) {
        points.binds = binds;
        points.influences[1] = { { UPPER, 1.0F } };
        const std::vector<glm::vec2> expected = drawn(limb(meshOf(points)), stand);
        points.influences[1] = {};
        same(drawn(limb(meshOf(points)), stand), expected);
        points.influences[1] = { { LOWER, 0.0F }, { UPPER, 0.0F } };
        same(drawn(limb(meshOf(points)), stand), expected);
    }
}

BOOST_AUTO_TEST_CASE(a_deform_moves_a_point_before_its_joints_do) {
    Vertices points = sleeve();
    points.binds = boundAt({ .lower = QUARTER });
    rig::attachment::Mesh mesh = meshOf(points);
    mesh.targets = { { glm::vec2(0.0F), glm::vec2(0.0F, 1.0F), glm::vec2(0.0F) } };
    const rig::Rig made = limb(mesh);
    rig::Pose pose = rig::rest(made);
    pose.slots[0].deforms = { { 0U, { 1.0F } } };
    std::vector<rig::Part> parts;
    rig::parts(made, pose, 0, &parts);
    BOOST_REQUIRE_EQUAL(parts.size(), 1U);
    // up at the bind is along the lower bone, which lies along +x at the setup pose
    BOOST_TEST(glm::distance(parts[0].positions[1], glm::vec2(4.0F, 0.0F)) < 1e-4F);
}

BOOST_AUTO_TEST_CASE(a_joint_set_up_at_no_size_moves_the_points_bound_to_it) {
    Vertices points = sleeve();
    points.binds = boundAt({ .lower = QUARTER });
    rig::Rig made = limb(meshOf(points));
    made.joints[LOWER].scale = glm::vec2(0.0F);
    rig::Pose pose = rig::rest(made);
    std::vector<rig::Part> parts;
    rig::parts(made, pose, 0, &parts);
    BOOST_REQUIRE_EQUAL(parts.size(), 1U);
    BOOST_TEST(glm::distance(parts[0].positions[1], glm::vec2(2.0F, 0.0F)) < 1e-4F);
    pose.joints[LOWER].scale = glm::vec2(1.0F);
    rig::parts(made, pose, 0, &parts);
    BOOST_REQUIRE_EQUAL(parts.size(), 1U);
    BOOST_TEST(glm::distance(parts[0].positions[1], glm::vec2(3.0F, 0.0F)) < 1e-4F);
}

BOOST_AUTO_TEST_CASE(outlines_and_clips_follow_their_binds) {
    Vertices points = sleeve();
    points.binds = boundAt({ .lower = QUARTER });
    const Stand stand{ .upper = 0.5F, .lower = -0.5F };
    const std::vector<glm::vec2> expected = drawn(limb(meshOf(points)), stand);

    const rig::Rig boxed = limb(rig::attachment::BoundingBox{ .vertices = points });
    const rig::Outline box = rig::outline(boxed, posed(boxed, stand), 0, 0).value_or(rig::Outline{});
    same(box.positions, expected);

    same(drawn(limb(rig::attachment::Clipping{ .vertices = points }), stand), expected);
}

BOOST_AUTO_TEST_CASE(a_bind_to_a_joint_the_rig_lacks_draws_nothing) {
    Vertices points = sleeve();
    points.binds = { { .joint = 7 } };
    BOOST_TEST(drawn(limb(meshOf(points)), {}).empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
