/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LoadedGlb.h"

#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/asset/media/kind/Rig.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {

namespace rig = v3d::animation::rig;

using Kind = v3d::asset::media::kind::Rig;

// a sleeve weighted across an elbow, bound in the setup pose
const char* const FIGURE = "rigs/figure.glb";

// a flag with a deform target, weighted to the joints a and b, and a path of six points
const char* const EFFECTS = "rigs/effects.glb";

constexpr float DEGREE = std::numbers::pi_v<float> / 180.0F;

// by node index in the figure's file: the joint nearLower. It is the last of the rig's joints
constexpr std::size_t FOREARM_NODE = 9;
constexpr std::size_t FOREARM = 6;

// by node index in the effects file: the joints a and b, and the path. The joints are the second
// and the third of the rig's
constexpr std::size_t A_NODE = 5;
constexpr std::size_t B_NODE = 3;
constexpr std::size_t PATH_NODE = 14;
constexpr std::size_t JOINT_A = 1;
constexpr std::size_t JOINT_B = 2;

// by accessor index in the effects file: the flag's six joints and weights, and the skin's
// matrices, which are in the order of the rig's joints
constexpr int JOINTS = 19;
constexpr int WEIGHTS = 20;
constexpr int BINDS = 5;

boost::json::object& nodeOf(boost::json::object& document, std::size_t index) {
    return document["nodes"].as_array()[index].as_object();
}

/**
 * Turn a joint's node at rest, which moves the setup pose away from the bind.
 **/
void turn(boost::json::object& document, std::size_t node, float angle) {
    nodeOf(document, node)["rotation"] = { 0.0F, 0.0F, std::sin(angle / 2.0F), std::cos(angle / 2.0F) };
}

/**
 * Take the shear and what is inherited off the joint b, so that every joint is its node's.
 **/
void plain(boost::json::object& document) {
    fixtures::extensionOf(nodeOf(document, B_NODE)) = boost::json::object();
}

/**
 * Weight the path as the flag is, with the flag's binds or none.
 **/
void weighted(boost::json::object& document, bool bound) {
    boost::json::object& path = fixtures::extensionOf(nodeOf(document, PATH_NODE));
    path["joints"] = JOINTS;
    path["weights"] = WEIGHTS;
    if (bound) {
        path["inverseBindMatrices"] = BINDS;
    }
}

boost::shared_ptr<Kind> loaded(const char* name, const fixtures::Change& change) {
    const auto asset = fixtures::loadChanged<Kind>(name, change);
    BOOST_REQUIRE_MESSAGE(asset.has_value(), (asset.has_value() ? std::string() : asset.error().reason));
    return *asset;
}

std::uint16_t slotNamed(const rig::Rig& figure, const std::string& name) {
    for (std::size_t index = 0; index < figure.slots.size(); index++) {
        if (figure.slots[index].name == name) {
            return static_cast<std::uint16_t>(index);
        }
    }
    BOOST_FAIL("the rig has no slot " << name);
    return 0;
}

std::vector<rig::Part> drawn(const rig::Rig& figure, const rig::Pose& pose) {
    std::vector<rig::Part> parts;
    rig::parts(figure, pose, 0, &parts);
    return parts;
}

std::vector<glm::vec2> meshIn(const rig::Rig& figure, const rig::Pose& pose, const std::string& slot) {
    for (const rig::Part& part : drawn(figure, pose)) {
        if (part.slot == slotNamed(figure, slot) && part.kind == rig::Part::Kind::Mesh) {
            return part.positions;
        }
    }
    return {};
}

std::vector<glm::vec2> pathIn(const rig::Rig& figure, const rig::Pose& pose) {
    return rig::outline(figure, pose, 0, slotNamed(figure, "track")).value_or(rig::Outline{}).positions;
}

void same(const std::vector<glm::vec2>& found, const std::vector<glm::vec2>& expected, const std::string& what) {
    BOOST_REQUIRE_EQUAL(found.size(), expected.size());
    for (std::size_t point = 0; point < found.size(); point++) {
        BOOST_TEST(glm::distance(found[point], expected[point]) < 1e-4F, what << "'s point " << point << " is at " << found[point].x << ", "
            << found[point].y << " rather than " << expected[point].x << ", " << expected[point].y);
    }
}

glm::vec2 turned(glm::vec2 point, glm::vec2 about, float angle) {
    const glm::vec2 from = point - about;
    return about + glm::vec2((from.x * std::cos(angle)) - (from.y * std::sin(angle)), (from.x * std::sin(angle)) + (from.y * std::cos(angle)));
}

/**
 * The rig with each mesh's points where they stand at the setup pose, and no binds. For a mesh
 * bound at the setup pose it is the same mesh.
 **/
rig::Rig heldAtSetup(const rig::Rig& figure) {
    rig::Rig held = figure;
    std::size_t meshes = 0;
    for (const rig::Part& part : drawn(figure, rig::rest(figure))) {
        if (rig::attachment::Mesh* mesh = std::get_if<rig::attachment::Mesh>(&held.attachments[part.attachment])) {
            BOOST_TEST(!mesh->vertices.binds.empty());
            mesh->vertices.positions = part.positions;
            mesh->vertices.binds.clear();
            meshes++;
        }
    }
    BOOST_TEST(meshes == 1U);
    return held;
}

/**
 * A file whose meshes were bound at the setup pose draws the parts it draws with its points held
 * there, all through its clip. The effects clip keys a deform, a shear and an inheritance.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_bound_at_the_setup_pose_test) {
    for (const char* const name : { FIGURE, EFFECTS }) {
        const auto asset = loaded(name, [](boost::json::object&) {});
        const rig::Rig& figure = *asset->figures()[0].rig;
        const rig::Rig held = heldAtSetup(figure);
        for (const float time : { 0.0F, 0.25F, 0.5F, 0.75F, 1.0F }) {
            rig::Pose pose = rig::rest(figure);
            rig::sample(figure, asset->figures()[0].clips[0], time, &pose);
            const std::vector<rig::Part> parts = drawn(figure, pose);
            const std::vector<rig::Part> expected = drawn(held, pose);
            BOOST_REQUIRE_EQUAL(parts.size(), expected.size());
            for (std::size_t part = 0; part < parts.size(); part++) {
                BOOST_TEST(parts[part].slot == expected[part].slot);
                same(parts[part].positions, expected[part].positions, figure.slots[parts[part].slot].name);
            }
        }
    }
}

/**
 * The figure's forearm set up 60 degrees from where the sleeve was bound to it. The sleeve stands
 * where glTF skins it at rest and at other angles, and is as it was bound where the forearm is
 * turned back.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_bound_away_from_the_setup_pose_test) {
    const float away = 60.0F * DEGREE;
    const auto asset = loaded(FIGURE, [away](boost::json::object& document) { turn(document, FOREARM_NODE, away); });
    const rig::Rig& figure = *asset->figures()[0].rig;
    BOOST_REQUIRE(figure.joints[FOREARM].name == "nearLower");
    const auto original = loaded(FIGURE, [](boost::json::object&) {});
    const rig::Rig& bound = *original->figures()[0].rig;
    const std::vector<glm::vec2> points = meshIn(bound, rig::rest(bound), "sleeve");

    const glm::vec2 elbow(0.25F, 1.1F);
    for (const float angle : { away, 0.0F, -45.0F * DEGREE, 100.0F * DEGREE }) {
        rig::Pose pose = rig::rest(figure);
        pose.joints[FOREARM].rotation = angle;
        std::vector<glm::vec2> expected;
        for (const glm::vec2& point : points) {
            // the points at the elbow are weighted half to each bone
            float share = point.y < elbow.y ? 1.0F : 0.0F;
            if (std::abs(point.y - elbow.y) < 0.01F) {
                share = 0.5F;
            }
            expected.push_back(((1.0F - share) * point) + (share * turned(point, elbow, angle)));
        }
        same(meshIn(figure, pose, "sleeve"), expected, "the sleeve");
    }
}

/**
 * A deform target's offsets are the file's, added before the joints move a point. With both the
 * flag's joints set up away from its bind, it bends in each pose as it does when they are not.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_bound_deform_test) {
    const auto away = loaded(EFFECTS, [](boost::json::object& document) {
        plain(document);
        turn(document, A_NODE, 1.0F);
        turn(document, B_NODE, -0.6F);
    });
    const auto original = loaded(EFFECTS, plain);
    const rig::Rig& figure = *away->figures()[0].rig;
    const rig::Rig& bound = *original->figures()[0].rig;
    BOOST_TEST(figure.joints[JOINT_A].rotation > 0.9F);
    for (const float angle : { 0.0F, 0.5F, -2.0F }) {
        rig::Pose pose = rig::rest(bound);
        const std::uint16_t flag = slotNamed(bound, "flag");
        pose.slots[flag].deformed = static_cast<std::int32_t>(bound.skins[0].attachments.at({ flag, 0 }));
        pose.slots[flag].deform = { 1.0F };
        pose.joints[JOINT_A].rotation = angle;
        pose.joints[JOINT_B].rotation = -angle;
        same(meshIn(figure, pose, "flag"), meshIn(bound, pose, "flag"), "the flag");
    }
}

/**
 * The points an attachment lists in the extension can have binds of their own.
 **/
BOOST_AUTO_TEST_CASE(gltf_rig_bound_vertices_test) {
    const auto unbound = loaded(EFFECTS, [](boost::json::object& document) {
        plain(document);
        weighted(document, false);
    });
    const auto original = loaded(EFFECTS, [](boost::json::object& document) {
        plain(document);
        weighted(document, true);
    });
    const auto away = loaded(EFFECTS, [](boost::json::object& document) {
        plain(document);
        weighted(document, true);
        turn(document, A_NODE, 1.0F);
        turn(document, B_NODE, -0.6F);
    });
    const rig::Rig& bound = *original->figures()[0].rig;
    const rig::Rig& figure = *away->figures()[0].rig;

    // the binds are measured from the space the points are in, and not from the path's node
    const std::vector<glm::vec2> points{ { 0.0F, 0.6F }, { 0.0F, 0.5F }, { 0.2F, 0.4F }, { 0.4F, 0.2F }, { 0.6F, 0.0F }, { 0.8F, -0.2F } };
    same(pathIn(bound, rig::rest(bound)), points, "the path");
    // without binds the path's node places them, a quarter turn round with the root
    same(pathIn(*unbound->figures()[0].rig, rig::rest(bound)), { { -0.6F, 0.0F }, { -0.5F, 0.0F }, { -0.4F, 0.2F }, { -0.2F, 0.4F }, { 0.0F, 0.6F }, { 0.2F, 0.8F } },
        "the path without binds");

    for (const float angle : { 0.0F, 0.5F, -2.0F }) {
        rig::Pose pose = rig::rest(bound);
        pose.joints[JOINT_A].rotation = angle;
        pose.joints[JOINT_B].rotation = -angle;
        same(pathIn(figure, pose), pathIn(bound, pose), "the path");
    }
}

BOOST_AUTO_TEST_CASE(gltf_rig_broken_binds_test) {
    fixtures::refused<Kind>(EFFECTS, "bind points that no joint weights", [](boost::json::object& document) {
        fixtures::extensionOf(nodeOf(document, PATH_NODE))["inverseBindMatrices"] = BINDS;
    });
    fixtures::refused<Kind>(EFFECTS, "do not give a matrix of floats", [](boost::json::object& document) {
        weighted(document, true);
        fixtures::extensionOf(nodeOf(document, PATH_NODE))["inverseBindMatrices"] = WEIGHTS;
    });
    // two matrices for three joints
    fixtures::refused<Kind>(EFFECTS, "do not give a matrix of floats", [](boost::json::object& document) {
        weighted(document, true);
        boost::json::array& accessors = document["accessors"].as_array();
        boost::json::object fewer = accessors[BINDS].as_object();
        fewer["count"] = 2;
        fixtures::extensionOf(nodeOf(document, PATH_NODE))["inverseBindMatrices"] = accessors.size();
        accessors.push_back(fewer);
    });
}

};  // namespace
