/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/Image.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/WeightKeys.h>

#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::interchange::WeightKeys;

BOOST_AUTO_TEST_SUITE(scene_test)

/**
 * An image is named after what its file calls it, with the extension of the format it is in and
 * with every character a file name cannot hold replaced. No two are the same but for their case.
 **/
BOOST_AUTO_TEST_CASE(an_image_has_a_file_name_of_its_own_test) {
    const std::string png = "\x89PNG\r\n";
    const std::string jpeg = "\xFF\xD8\xFF\xE0";
    std::vector<v3d::interchange::Image> images;

    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "bark", png), "bark.png");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "Bark.PNG", png), "Bark_1.PNG");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "a/b:c", png), "a_b_c.png");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "leaf.v2", jpeg), "leaf.v2.jpg");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "moss.jpeg", jpeg), "moss.jpeg");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "", png), "image.png");
    BOOST_CHECK_EQUAL(v3d::interchange::addImage(&images, "odd.ktx2", "none known"), "odd.ktx2");
    BOOST_REQUIRE_EQUAL(images.size(), 7U);
    BOOST_CHECK_EQUAL(images[3].name, "leaf.v2.jpg");
    BOOST_CHECK(images[3].bytes == jpeg);
}

/**
 * A slot is named after its material, and one whose name is taken is numbered.
 **/
BOOST_AUTO_TEST_CASE(a_slot_has_a_name_of_its_own_test) {
    std::vector<v3d::interchange::mesh::Slot> slots;

    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addSlot(&slots, "Paint", 4), 0U);
    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addSlot(&slots, "Paint", 5), 1U);
    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addSlot(&slots, "", std::nullopt), 2U);
    BOOST_CHECK_EQUAL(slots[1].name, "Paint_1");
    BOOST_CHECK(slots[1].material == 5U);
    BOOST_CHECK_EQUAL(slots[2].name, "material");
}

/**
 * A target keeps its name, and one whose name is taken is numbered.
 **/
BOOST_AUTO_TEST_CASE(a_target_has_a_name_of_its_own_test) {
    std::vector<v3d::interchange::mesh::Target> targets;

    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addTarget(&targets, { .name = "Smile" }), 0U);
    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addTarget(&targets, { .name = "Smile" }), 1U);
    BOOST_CHECK_EQUAL(v3d::interchange::mesh::addTarget(&targets, {}), 2U);
    BOOST_CHECK_EQUAL(targets[0].name, "Smile");
    BOOST_CHECK_EQUAL(targets[1].name, "Smile_1");
    BOOST_CHECK_EQUAL(targets[2].name, "target");
}

/**
 * A clip keeps its name, and one whose name is taken is numbered.
 **/
BOOST_AUTO_TEST_CASE(a_clip_has_a_name_of_its_own_test) {
    std::vector<v3d::interchange::clip::Clip> clips;

    BOOST_CHECK_EQUAL(v3d::interchange::clip::addClip(&clips, { .name = "Walk" }), 0U);
    BOOST_CHECK_EQUAL(v3d::interchange::clip::addClip(&clips, { .name = "Walk" }), 1U);
    BOOST_CHECK_EQUAL(v3d::interchange::clip::addClip(&clips, {}), 2U);
    BOOST_CHECK_EQUAL(clips[0].name, "Walk");
    BOOST_CHECK_EQUAL(clips[1].name, "Walk_1");
    BOOST_CHECK_EQUAL(clips[2].name, "clip");
}

/**
 * Weights play as their interpolation says, and hold the first key's before it and the last key's
 * after it. Keys without a weight for each target at each time give none.
 **/
BOOST_AUTO_TEST_CASE(keyed_weights_play_test) {
    WeightKeys keys{ .times = { 1.0F, 3.0F }, .values = { 0.0F, 1.0F, 1.0F, 0.0F } };
    const auto at = [&keys](float time) { return v3d::interchange::sample(keys, time); };

    BOOST_CHECK(at(0.0F) == std::vector<float>({ 0.0F, 1.0F }));
    BOOST_CHECK(at(1.5F) == std::vector<float>({ 0.25F, 0.75F }));
    BOOST_CHECK(at(3.0F) == std::vector<float>({ 1.0F, 0.0F }));
    BOOST_CHECK(at(9.0F) == std::vector<float>({ 1.0F, 0.0F }));

    keys.interpolation = v3d::interchange::Channel::Interpolation::Step;
    BOOST_CHECK(at(2.9F) == std::vector<float>({ 0.0F, 1.0F }));

    keys.interpolation = v3d::interchange::Channel::Interpolation::CubicSpline;
    BOOST_CHECK(!v3d::interchange::fits(keys, 2));
    BOOST_CHECK(at(2.0F).empty());
    keys.inTangents.assign(4, 0.0F);
    keys.outTangents = { 1.0F, 0.0F, 0.0F, 0.0F };
    BOOST_CHECK(v3d::interchange::fits(keys, 2));
    BOOST_CHECK(!v3d::interchange::fits(keys, 3));
    // halfway along two seconds, a tangent of one adds an eighth of them
    BOOST_CHECK(at(2.0F) == std::vector<float>({ 0.75F, 0.5F }));
}

/**
 * A point's influences are in the order of the joints, each once. A weight that is nothing, or no
 * number, adds none.
 **/
BOOST_AUTO_TEST_CASE(a_points_influences_are_in_order_test) {
    v3d::interchange::mesh::Influences influences;
    v3d::interchange::mesh::addInfluence(&influences, { .joint = 4, .weight = 0.25F });
    v3d::interchange::mesh::addInfluence(&influences, { .joint = 1, .weight = 0.5F });
    v3d::interchange::mesh::addInfluence(&influences, { .joint = 4, .weight = 0.5F });
    v3d::interchange::mesh::addInfluence(&influences, { .joint = 2, .weight = 0.0F });
    v3d::interchange::mesh::addInfluence(&influences, { .joint = 2, .weight = -1.0F });
    v3d::interchange::mesh::addInfluence(&influences, { .joint = 2, .weight = std::numeric_limits<float>::quiet_NaN() });

    BOOST_CHECK(influences == v3d::interchange::mesh::Influences({ { .joint = 1, .weight = 0.5F }, { .joint = 4, .weight = 0.75F } }));
}

/**
 * A skin fits a mesh when each of its joints is a node of the scene, there once, and the mesh's
 * points name no other joint.
 **/
BOOST_AUTO_TEST_CASE(a_skin_fits_the_mesh_its_joints_move_test) {
    using v3d::interchange::skin::fits;
    using v3d::interchange::skin::Skin;
    v3d::interchange::Mesh mesh;
    mesh.points.resize(2);
    mesh.influences = { { { .joint = 1, .weight = 1.0F } }, {} };
    const Skin skin{ .name = "rig", .joints = { { .node = 2 }, { .node = 0 } } };

    BOOST_CHECK(fits(skin, mesh, 3));
    BOOST_CHECK(!fits(skin, mesh, 2));
    BOOST_CHECK(!fits({ .joints = { { .node = 2 } } }, mesh, 3));
    BOOST_CHECK(!fits({ .joints = { { .node = 2 }, { .node = 2 } } }, mesh, 3));
    BOOST_CHECK(!fits({}, mesh, 3));
    mesh.influences.pop_back();
    BOOST_CHECK(!fits(skin, mesh, 3));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
