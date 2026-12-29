/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LoadedGlb.h"

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/asset/media/kind/Model.h>
#include <api/model/Model.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::animation::Channel;
using v3d::asset::media::kind::Model;

// a chain of joints, root, middle and top, each a unit above the last. Its clips are a
// quarter turn about z over a second, the same turn stepped, and a cubic spline that raises
// a joint. api/asset/tests/generators/make_skin_fixture.ts generates it
const char* const SKINNED = "skins/bending_strip.glb";

// the file's nodes, and the one the tests add
constexpr std::size_t ARMATURE = 1;
constexpr std::size_t ROOT = 2;
constexpr std::size_t MIDDLE = 3;
constexpr std::size_t TOP = 4;
constexpr std::size_t TIP = 5;
constexpr std::size_t GROUP = 6;

// the file's clips
constexpr std::size_t BEND = 0;
constexpr std::size_t STEP = 1;
constexpr std::size_t CUBIC = 2;

constexpr glm::vec3 UP(0.0F, 1.0F, 0.0F);

/**
 * A node and the child it has in the file.
 **/
struct Pair final {
    std::size_t above;
    std::size_t below;
};

/**
 * A time in one of the clips.
 **/
struct Moment final {
    std::size_t clip;
    float time;
};

/**
 * What a channel moves.
 **/
struct Target final {
    std::size_t node;
    const char* path;
};

boost::json::object& node(boost::json::object& document, std::size_t index) {
    return document["nodes"].as_array()[index].as_object();
}

/**
 * Put a group with a transform between one node and its child.
 **/
void group(boost::json::object& document, const Pair& pair, const boost::json::object& transform) {
    boost::json::object added = transform;
    added["name"] = "group";
    added["children"] = boost::json::array{ pair.below };
    document["nodes"].as_array().push_back(added);
    node(document, pair.above)["children"] = boost::json::array{ GROUP };
}

/**
 * Make a clip's first channel move another node.
 **/
void retarget(boost::json::object& document, std::size_t clip, const Target& to) {
    boost::json::object& target = fixtures::animationOf(document, clip)["channels"].as_array()[0].as_object()["target"].as_object();
    target["node"] = to.node;
    target["path"] = to.path;
}

boost::shared_ptr<Model> load(const fixtures::Change& change) {
    const auto loaded = fixtures::loadChanged<Model>(SKINNED, change);
    BOOST_REQUIRE_MESSAGE(loaded.has_value(), "the changed file did not load");
    return *loaded;
}

/**
 * Where a joint stands in a pose of a model.
 **/
glm::mat4 stands(const v3d::model::Model& model, const v3d::animation::Pose& pose, std::size_t joint) {
    std::vector<glm::mat4> palette;
    v3d::animation::palette(model.skeleton(), pose, &palette);
    return palette.at(joint) * glm::inverse(model.skeleton().joints.at(joint).inverseBind);
}

glm::mat4 atRest(const v3d::model::Model& model, std::size_t joint) {
    return stands(model, v3d::animation::rest(model.skeleton()), joint);
}

glm::mat4 at(const v3d::model::Model& model, const Moment& moment, std::size_t joint) {
    v3d::animation::Pose pose = v3d::animation::rest(model.skeleton());
    v3d::animation::sample(model.clips().at(moment.clip), moment.time, &pose);
    return stands(model, pose, joint);
}

void same(const glm::mat4& found, const glm::mat4& expected, float within = 1e-5F) {
    for (glm::length_t column = 0; column < 4; column++) {
        BOOST_TEST(glm::distance(found[column], expected[column]) <= within,
            "column " << column << " is " << found[column].x << ", " << found[column].y << ", " << found[column].z << " and not "
                      << expected[column].x << ", " << expected[column].y << ", " << expected[column].z);
    }
}

glm::mat4 moved(const glm::vec3& by) {
    return glm::translate(glm::mat4(1.0F), by);
}

glm::mat4 turned(float angle) {
    return glm::rotate(glm::mat4(1.0F), angle, glm::vec3(0.0F, 0.0F, 1.0F));
}

glm::mat4 scaled(const glm::vec3& by) {
    return glm::scale(glm::mat4(1.0F), by);
}

/** An angle about z as the file writes it. **/
boost::json::array turn(double angle) {
    return { 0.0, 0.0, std::sin(angle / 2.0), std::cos(angle / 2.0) };
}

bool noted(const Model& model, const std::string& text) {
    return std::ranges::any_of(model.notes(), [&text](const std::string& note) { return note.find(text) != std::string::npos; });
}

BOOST_AUTO_TEST_SUITE(gltf_between_joints_suite)

BOOST_AUTO_TEST_CASE(a_group_between_two_joints_places_the_joint_below_it) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "translation", { 3, 0, 2 } }, { "rotation", turn(glm::half_pi<double>()) }, { "scale", { 2, 2, 2 } } });
    });
    BOOST_REQUIRE_EQUAL(model->model()->skeleton().joints.size(), 3U);
    BOOST_CHECK_EQUAL(model->model()->skeleton().joints[2].parent, 1);
    const glm::mat4 placed = moved(glm::vec3(3.0F, 0.0F, 2.0F)) * turned(glm::half_pi<float>()) * scaled(glm::vec3(2.0F));
    same(atRest(*model->model(), 2), moved(UP) * placed * moved(UP));
    same(atRest(*model->model(), 1), moved(UP));
    BOOST_CHECK(!noted(*model, "shear"));
}

BOOST_AUTO_TEST_CASE(a_group_given_as_a_mirroring_matrix_places_the_joint_below_it) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "matrix", { -1, 0, 0, 0, 0, 3, 0, 0, 0, 0, 1, 0, 0, 5, 0, 1 } } });
    });
    same(atRest(*model->model(), 2), moved(UP) * moved(glm::vec3(0.0F, 5.0F, 0.0F)) * scaled(glm::vec3(-1.0F, 3.0F, 1.0F)) * moved(UP));
    BOOST_CHECK(!noted(*model, "shear"));
}

/**
 * A joint has no shear, so it takes the turn nearest to the file's, and the note says so. What is
 * left of the matrix without the nearest turn is symmetric.
 **/
BOOST_AUTO_TEST_CASE(a_shear_from_a_group_is_left_out_and_noted) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "scale", { 1, 3, 1 } } });
        node(document, TOP)["rotation"] = turn(glm::quarter_pi<double>());
    });
    const v3d::animation::Skeleton::Joint& top = model->model()->skeleton().joints[2];
    BOOST_CHECK_SMALL(glm::distance(top.translation, glm::vec3(0.0F, 3.0F, 0.0F)), 1e-5F);
    const glm::mat3 left = glm::transpose(glm::mat3_cast(top.rotation)) * glm::mat3(scaled(glm::vec3(1.0F, 3.0F, 1.0F)) * turned(glm::quarter_pi<float>()));
    BOOST_CHECK_SMALL(left[0][1] - left[1][0], 1e-5F);
    BOOST_CHECK_SMALL(glm::distance(top.scale, glm::vec3(left[0][0], left[1][1], left[2][2])), 1e-5F);
    BOOST_CHECK(noted(*model, "shear"));
}

BOOST_AUTO_TEST_CASE(a_group_scaled_to_nothing_leaves_the_joint_a_place) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "scale", { 0, 0, 0 } } });
        retarget(document, BEND, { GROUP, "rotation" });
    });
    same(atRest(*model->model(), 2), moved(UP) * scaled(glm::vec3(0.0F)));
    same(at(*model->model(), { BEND, 0.5F }, 2), moved(UP) * scaled(glm::vec3(0.0F)));
}

BOOST_AUTO_TEST_CASE(a_clips_keys_of_a_group_move_the_joint_below_it) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "translation", { 1, 0, 0 } }, { "scale", { 1, 2, 1 } } });
        retarget(document, BEND, { GROUP, "rotation" });
        retarget(document, STEP, { GROUP, "rotation" });
    });
    const auto expected = [](float angle) {
        return moved(UP) * moved(glm::vec3(1.0F, 0.0F, 0.0F)) * turned(angle) * scaled(glm::vec3(1.0F, 2.0F, 1.0F)) * moved(UP);
    };
    // the turn between two samples is within a fraction of a thousandth of the file's
    for (const float time : { 0.0F, 0.1F, 0.337F, 0.5F, 0.99F, 1.0F, 2.0F }) {
        BOOST_TEST_CONTEXT("at " << time) {
            same(at(*model->model(), { BEND, time }, 2), expected(glm::half_pi<float>() * std::min(time, 1.0F)), 5e-4F);
            same(at(*model->model(), { STEP, time }, 2), expected(time < 1.0F ? 0.0F : glm::half_pi<float>()));
        }
    }
    BOOST_CHECK_EQUAL(model->model()->clips().at(BEND).duration, 1.0F);
}

/**
 * The keys of a joint below a still group stay the file's own keys, so the joint is where the file
 * has it between them as well.
 **/
BOOST_AUTO_TEST_CASE(a_joints_own_keys_are_kept_below_a_still_group) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "translation", { 3, 0, 2 } }, { "rotation", turn(glm::half_pi<double>()) }, { "scale", { 2, 2, 2 } } });
        retarget(document, BEND, { TOP, "rotation" });
        // the bend's other channel goes from nothing to a unit along y
        fixtures::animationOf(document, BEND)["channels"].as_array()[1].as_object()["target"] = { { "node", TOP }, { "path", "scale" } };
    });
    const glm::mat4 placed = moved(UP) * moved(glm::vec3(3.0F, 0.0F, 2.0F)) * turned(glm::half_pi<float>()) * scaled(glm::vec3(2.0F));

    const std::vector<Channel>& cubic = model->model()->clips().at(CUBIC).channels;
    BOOST_REQUIRE_EQUAL(cubic.size(), 1U);
    BOOST_CHECK(cubic[0].interpolation == Channel::Interpolation::CubicSpline);
    BOOST_CHECK_EQUAL(cubic[0].times.size(), 2U);
    same(at(*model->model(), { CUBIC, 0.5F }, 2), placed * moved(glm::vec3(0.25F, 1.5F, 0.0F)));

    BOOST_REQUIRE_EQUAL(model->model()->clips().at(BEND).channels.size(), 2U);
    BOOST_CHECK_EQUAL(model->model()->clips().at(BEND).channels[0].times.size(), 2U);
    same(at(*model->model(), { BEND, 0.5F }, 2), placed * moved(UP) * turned(glm::quarter_pi<float>()) * scaled(glm::vec3(0.0F, 0.5F, 0.0F)));
}

BOOST_AUTO_TEST_CASE(a_joints_own_keys_are_sampled_below_an_uneven_group) {
    const boost::shared_ptr<Model> model = load([](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, { { "scale", { 1, 3, 1 } } });
    });
    for (const float time : { 0.0F, 0.25F, 0.5F, 1.0F }) {
        // a cubic spline from (0, 1, 0) to (0, 2, 0), leaving along x and arriving along -x
        const glm::vec3 rise((time * time * time) - (2.0F * time * time) + time - ((time * time * time) - (time * time)),
            1.0F + (3.0F * time * time) - (2.0F * time * time * time), 0.0F);
        same(at(*model->model(), { CUBIC, time }, 2), moved(UP) * scaled(glm::vec3(1.0F, 3.0F, 1.0F)) * moved(rise), 5e-4F);
    }
}

/**
 * The skeleton's root is the place of what the first root joint is under. Another root joint may be
 * under something else.
 **/
BOOST_AUTO_TEST_CASE(a_second_root_joint_stands_where_its_own_parents_put_it) {
    const boost::shared_ptr<Model> below = load([](boost::json::object& document) {
        node(document, ARMATURE)["translation"] = { 0, 0, 4 };
        group(document, { ROOT, MIDDLE }, { { "translation", { 5, 0, 0 } } });
        node(document, ROOT).erase("children");
        node(document, ARMATURE)["children"] = boost::json::array{ ROOT, GROUP };
        retarget(document, BEND, { GROUP, "rotation" });
    });
    BOOST_CHECK_EQUAL(below->model()->skeleton().joints[1].parent, -1);
    const glm::mat4 armature = moved(glm::vec3(0.0F, 0.0F, 4.0F));
    const glm::mat4 across = moved(glm::vec3(5.0F, 0.0F, 0.0F));
    same(atRest(*below->model(), 1), armature * across * moved(UP));
    same(at(*below->model(), { BEND, 1.0F }, 1), armature * across * turned(glm::half_pi<float>()) * moved(UP));

    const boost::shared_ptr<Model> beside = load([](boost::json::object& document) {
        node(document, ARMATURE)["translation"] = { 0, 0, 4 };
        group(document, { ARMATURE, ROOT }, { { "translation", { 5, 0, 0 } } });
        node(document, ROOT).erase("children");
        node(document, ARMATURE)["children"] = boost::json::array{ GROUP, MIDDLE };
    });
    same(atRest(*beside->model(), 0), armature * across);
    same(atRest(*beside->model(), 1), armature * moved(UP));
}

/**
 * A mesh is moved by a joint alone, so one on an animated group does not move with the group.
 **/
BOOST_AUTO_TEST_CASE(a_mesh_on_an_animated_group_is_noted) {
    const auto hang = [](boost::json::object& document) {
        group(document, { MIDDLE, TOP }, {});
        node(document, TOP).erase("children");
        node(document, GROUP)["children"] = boost::json::array{ TOP, TIP };
    };
    const char* const note = "stand between two joints";
    BOOST_CHECK(!noted(*load(hang), note));
    BOOST_CHECK(noted(*load([&hang](boost::json::object& document) {
        hang(document);
        retarget(document, BEND, { GROUP, "rotation" });
    }), note));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
