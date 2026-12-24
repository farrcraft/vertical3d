/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/tests/Shapes.h>
#include <api/type/Transform.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::test {

/**
 * Where a node stands in the scene at a time, by its keys and its parents'.
 **/
inline glm::mat4 standing(std::size_t node, const Scene& scene, float time) {
    v3d::type::Transform placement = scene.nodes[node].placement;
    for (const Channel& channel : scene.channels) {
        if (channel.node != node) {
            continue;
        }
        const glm::vec4 value = sample(channel, time);
        if (channel.path == Channel::Path::Translation) {
            placement.position = glm::vec3(value);
        } else if (channel.path == Channel::Path::Rotation) {
            placement.rotation = glm::quat(value.w, value.x, value.y, value.z);
        } else if (channel.path == Channel::Path::Scale) {
            placement.scale = glm::vec3(value);
        }
    }
    const std::optional<std::size_t> parent = scene.nodes[node].parent;
    return parent ? standing(*parent, scene, time) * placement.matrix() : placement.matrix();
}

/**
 * Where the points of the mesh of the node with a name are in the scene at a time, moved by its
 * targets and then by its skin.
 **/
inline std::vector<glm::vec3> placesAt(const Scene& scene, const std::string& name, float time) {
    const std::size_t node = nodeCalled(scene, name);
    const Mesh& mesh = scene.meshes[*scene.nodes[node].mesh];
    std::vector<glm::vec3> places = pointsAt(scene, name, time);
    for (std::size_t point = 0; point < places.size(); point++) {
        const glm::vec4 from(places[point], 1.0F);
        glm::vec4 sum(0.0F);
        if (scene.nodes[node].skin) {
            for (const mesh::Influence& influence : mesh.influences[point]) {
                const skin::Skin::Joint& joint = scene.skins[*scene.nodes[node].skin].joints[influence.joint];
                sum += influence.weight * (standing(joint.node, scene, time) * joint.inverseBind * from);
            }
        }
        places[point] = glm::vec3(sum.w > 0.0F ? sum / sum.w : standing(node, scene, time) * from);
    }
    return places;
}

/** The index of a mesh's point at a place, which the test requires to be there. **/
inline std::size_t pointAt(const Mesh& mesh, const glm::vec3& place) {
    const auto found = std::ranges::find_if(mesh.points, [&place](const glm::vec3& point) { return glm::length(point - place) < 0.0001F; });
    BOOST_REQUIRE(found != mesh.points.end());
    return static_cast<std::size_t>(found - mesh.points.begin());
}

/**
 * Check that the mesh of a node read back stands where the one written does, at each frame. No two
 * points of the mesh written are in one place.
 **/
inline void checkPlaces(const Scene& actual, const Scene& expected, const std::string& name) {
    const Mesh& after = actual.meshes[*actual.nodes[nodeCalled(actual, name)].mesh];
    const Mesh& before = expected.meshes[*expected.nodes[nodeCalled(expected, name)].mesh];
    BOOST_TEST_CONTEXT(name) {
        BOOST_CHECK_EQUAL(after.points.size(), before.points.size());
        for (const float time : frameTimes()) {
            const std::vector<glm::vec3> found = placesAt(actual, name, time);
            const std::vector<glm::vec3> wanted = placesAt(expected, name, time);
            for (std::size_t point = 0; point < found.size(); point++) {
                checkNear(found[point], wanted[pointAt(before, after.points[point])]);
            }
        }
    }
}

/**
 * Two squares that two joints of a turned and scaled rig bend, and two targets move, over a second.
 * The mesh was bound at a pose that is not the joints' at rest. Its last point follows no joint,
 * and another has a weight above one. Body, which holds it, is beneath the rig with a place of its
 * own.
 **/
inline Scene following() {
    const auto node = [](const std::string& name, std::optional<std::size_t> parent, const glm::vec3& position) {
        Node made;
        made.name = name;
        made.parent = parent;
        made.placement.position = position;
        return made;
    };
    Scene scene;
    scene.timeline = { .rate = 24.0F, .start = 0.0F, .end = 1.0F };
    scene.nodes = { node("Rig", std::nullopt, { 0.0F, 0.0F, 1.0F }), node("Lower", 0, glm::vec3(0.0F)), node("Upper", 1, { 0.0F, 1.0F, 0.0F }),
        node("Body", 0, { 0.0F, 0.0F, 0.25F }) };
    scene.nodes[0].placement.rotation = glm::angleAxis(glm::radians(30.0F), glm::vec3(0.0F, 1.0F, 0.0F));
    scene.nodes[0].placement.scale = glm::vec3(0.5F);
    scene.nodes[3].mesh = 0;
    scene.nodes[3].skin = 0;
    scene.nodes[3].weights = { 0.25F, 0.5F };
    scene.meshes = { blended("BodyMesh") };
    scene.meshes[0].influences = { { { .joint = 0, .weight = 1.0F } }, { { .joint = 0, .weight = 0.5F }, { .joint = 1, .weight = 0.5F } },
        { { .joint = 1, .weight = 1.0F } }, { { .joint = 0, .weight = 0.25F }, { .joint = 1, .weight = 0.75F } }, { { .joint = 1, .weight = 3.0F } }, {} };
    const glm::mat4 lower = glm::translate(glm::mat4(1.0F), glm::vec3(0.5F, 0.0F, 0.0F));
    const glm::mat4 upper = glm::rotate(glm::translate(lower, glm::vec3(0.0F, 1.0F, 0.0F)), 0.5F, glm::vec3(0.0F, 0.0F, 1.0F));
    scene.skins = { { .name = "BodySkin", .joints = { { .node = 1, .inverseBind = glm::inverse(lower) }, { .node = 2, .inverseBind = glm::inverse(upper) } } } };
    Channel bend;
    bend.node = 2;
    bend.path = Channel::Path::Rotation;
    // an even turn. Blender slerps no keys, so a case that asks it about a frame needs a key there
    bend.times = { 0.0F, 0.75F, 1.0F };
    for (const float time : bend.times) {
        const glm::quat turned = glm::angleAxis(glm::radians(90.0F * time), glm::vec3(1.0F, 0.0F, 0.0F));
        bend.values.emplace_back(turned.x, turned.y, turned.z, turned.w);
    }
    scene.channels = { bend };
    scene.weightKeys = { keysOf(3, Channel::Interpolation::Linear) };
    return scene;
}

};  // namespace v3d::interchange::test
