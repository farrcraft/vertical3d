/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::test {

/**
 * Two squares side by side, facing +z, with two targets. Smile lifts the corner at the origin and
 * turns its normal, and Frown lowers the far edge of the second square.
 **/
inline Mesh blended(const std::string& name) {
    Mesh mesh;
    mesh.name = name;
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 2.0F, 0.0F, 0.0F }, { 2.0F, 1.0F, 0.0F } };
    mesh.counts = { 4, 4 };
    mesh.indices = { 0, 1, 2, 3, 1, 4, 5, 2 };
    const glm::vec3 up(0.0F, 0.0F, 1.0F);
    const glm::vec3 none(0.0F);
    mesh.normals = mesh::Attribute<glm::vec3>{ .name = "normals", .domain = mesh::Domain::Point, .values = std::vector<glm::vec3>(6, up) };
    mesh.targets = { { .name = "Smile", .points = { { 0.0F, 0.0F, 0.5F }, none, none, none, none, none },
                         .normals = { { 0.6F, 0.0F, -0.2F }, none, none, none, none, none } },
        { .name = "Frown", .points = { none, none, none, none, { 0.0F, 0.0F, -0.25F }, { 0.0F, 0.0F, -0.25F } }, .normals = std::vector<glm::vec3>(6, none) } };
    return mesh;
}

/**
 * A square whose far edge lifts by one unit in a second, with its normals.
 **/
inline Mesh keyed(const std::string& name) {
    Mesh mesh;
    mesh.name = name;
    mesh.points = { { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 0.0F, 1.0F, 0.0F } };
    mesh.counts = { 4 };
    mesh.indices = { 0, 1, 2, 3 };
    mesh.normals = mesh::Attribute<glm::vec3>{ .name = "normals", .domain = mesh::Domain::Point,
        .values = std::vector<glm::vec3>(4, glm::vec3(0.0F, 0.0F, 1.0F)) };
    for (const float height : { 0.0F, 0.75F, 1.0F }) {
        mesh::PointKey key{ .time = height, .points = mesh.points };
        key.points[2].z = height;
        key.points[3].z = height;
        key.normals.assign(4, glm::normalize(glm::vec3(0.0F, -height, 1.0F)));
        mesh.pointKeys.push_back(key);
    }
    return mesh;
}

inline Node holding(const std::string& name, std::size_t mesh, const std::vector<float>& weights, float along) {
    Node node;
    node.name = name;
    node.mesh = mesh;
    node.weights = weights;
    node.placement.position = glm::vec3(along, 0.0F, 0.0F);
    return node;
}

/**
 * Keys of two weights over a second, from the weights a node of deforming() has at rest.
 **/
inline WeightKeys keysOf(std::size_t node, Channel::Interpolation interpolation) {
    WeightKeys keys{ .node = node, .interpolation = interpolation, .times = { 0.0F, 0.5F, 1.0F }, .values = { 0.25F, 0.5F, 1.0F, 0.0F, 0.5F, 1.0F } };
    if (interpolation == Channel::Interpolation::CubicSpline) {
        keys.inTangents = { 0.0F, 0.0F, 0.5F, -0.5F, 0.0F, 1.0F };
        keys.outTangents = { 1.0F, 0.0F, 0.0F, 0.5F, 0.0F, 0.0F };
    }
    return keys;
}

/**
 * Meshes that deform by targets: one a node holds alone, one with a node beneath it, and one that
 * two nodes hold at weights of their own. Each kind of interpolation keys one, over 24 frames.
 **/
inline Scene deforming() {
    Scene scene;
    scene.timeline = { .rate = 24.0F, .start = 0.0F, .end = 1.0F };
    scene.meshes = { blended("FaceMesh"), blended("HeadMesh"), blended("TwinMesh") };
    scene.nodes = { holding("Face", 0, { 0.25F, 0.5F }, 0.0F), holding("Head", 1, { 0.25F, 0.5F }, 3.0F), holding("First", 2, { 0.25F, 0.5F }, 6.0F),
        holding("Second", 2, { 0.0F, 0.75F }, 9.0F) };
    Node beneath;
    beneath.name = "Beneath";
    beneath.parent = 1;
    scene.nodes.push_back(beneath);
    scene.weightKeys = { keysOf(0, Channel::Interpolation::Linear), keysOf(1, Channel::Interpolation::Step), keysOf(2, Channel::Interpolation::CubicSpline) };
    return scene;
}

/**
 * The node of a scene with a name, which the test requires to be there.
 **/
inline std::size_t nodeCalled(const Scene& scene, std::string_view name) {
    const auto found = std::ranges::find(scene.nodes, name, &Node::name);
    BOOST_REQUIRE_MESSAGE(found != scene.nodes.end(), "no node is named " << name);
    return static_cast<std::size_t>(found - scene.nodes.begin());
}

/**
 * The weights of the node with a name at a time, one for each target of its mesh: its keys', or
 * those at rest when it has none.
 **/
inline std::vector<float> weightsAt(const Scene& scene, const std::string& name, float time) {
    const std::size_t node = nodeCalled(scene, name);
    const std::size_t targets = scene.meshes[*scene.nodes[node].mesh].targets.size();
    const auto keys = std::ranges::find(scene.weightKeys, node, &WeightKeys::node);
    if (keys != scene.weightKeys.end()) {
        return sample(*keys, time);
    }
    std::vector<float> rest = scene.nodes[node].weights;
    rest.resize(targets, 0.0F);
    return rest;
}

/**
 * Where the points of the mesh of the node with a name are at a time, in the node's space.
 **/
inline std::vector<glm::vec3> pointsAt(const Scene& scene, const std::string& name, float time) {
    const Mesh& mesh = scene.meshes[*scene.nodes[nodeCalled(scene, name)].mesh];
    std::vector<glm::vec3> places = mesh.points;
    const std::vector<float> weights = weightsAt(scene, name, time);
    for (std::size_t target = 0; target < weights.size(); target++) {
        for (std::size_t point = 0; point < places.size(); point++) {
            places[point] += mesh.targets[target].points[point] * weights[target];
        }
    }
    return places;
}

inline void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(glm::length(actual - expected), 0.0001F);
}

/**
 * Check that the nodes of a scene read back have the weights of those written, at rest and at each
 * of some times, for targets of the same names in the same order.
 **/
inline void checkWeights(const Scene& actual, const Scene& expected, const std::vector<float>& times) {
    for (std::size_t written = 0; written < expected.nodes.size(); written++) {
        if (!expected.nodes[written].mesh) {
            continue;
        }
        BOOST_TEST_CONTEXT(expected.nodes[written].name) {
            const std::size_t read = nodeCalled(actual, expected.nodes[written].name);
            BOOST_REQUIRE(actual.nodes[read].mesh);
            const std::vector<mesh::Target>& before = expected.meshes[*expected.nodes[written].mesh].targets;
            const std::vector<mesh::Target>& after = actual.meshes[*actual.nodes[read].mesh].targets;
            BOOST_REQUIRE_EQUAL(after.size(), before.size());
            for (std::size_t target = 0; target < before.size(); target++) {
                BOOST_CHECK_EQUAL(after[target].name, before[target].name);
            }
            BOOST_REQUIRE_EQUAL(actual.nodes[read].weights.size(), before.size());
            for (std::size_t target = 0; target < before.size(); target++) {
                BOOST_CHECK_CLOSE(actual.nodes[read].weights[target], expected.nodes[written].weights[target], 0.01F);
            }
            for (const float time : times) {
                const std::vector<float> wanted = weightsAt(expected, expected.nodes[written].name, time);
                const std::vector<float> found = weightsAt(actual, expected.nodes[written].name, time);
                for (std::size_t target = 0; target < before.size(); target++) {
                    BOOST_CHECK_SMALL(found[target] - wanted[target], 0.0001F);
                }
            }
        }
    }
}

/**
 * The times of the frames of a scene of a second, at 24 frames a second.
 **/
inline std::vector<float> frameTimes() {
    std::vector<float> times;
    for (int frame = 0; frame <= 24; frame++) {
        times.push_back(static_cast<float>(frame) / 24.0F);
    }
    return times;
}

};  // namespace v3d::interchange::test
