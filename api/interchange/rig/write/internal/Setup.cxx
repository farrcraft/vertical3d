/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Above.h"
#include "Setup.h"

#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::rig::write::internal {

namespace {

namespace rig = v3d::animation::rig;

/**
 * Below this, a joint is taken to be scaled to nothing.
 **/
constexpr float NO_SIZE = 1e-12F;

/**
 * The node a node is a child of, or none for one that is written at the top of the scene.
 **/
std::optional<std::size_t> parentOf(const Scene& scene, std::size_t node) {
    const std::optional<std::size_t>& parent = scene.nodes[node].parent;
    return parent && *parent < node ? parent : std::nullopt;
}

bool finite(const rig::Joint& joint) {
    const float sum = joint.translation.x + joint.translation.y + joint.rotation + joint.scale.x + joint.scale.y + joint.shear.x + joint.shear.y + joint.length;
    return std::isfinite(sum);
}

/**
 * A transform in the plane as one in space, which leaves z as it is.
 **/
glm::mat4 raised(const glm::mat3& flat) {
    return glm::mat4(glm::vec4(flat[0].x, flat[0].y, 0.0F, 0.0F), glm::vec4(flat[1].x, flat[1].y, 0.0F, 0.0F), glm::vec4(0.0F, 0.0F, 1.0F, 0.0F),
        glm::vec4(flat[2].x, flat[2].y, 0.0F, 1.0F));
}

Above aboveOf(const Scene& scene, std::size_t node, const std::map<std::size_t, std::uint16_t>& joints) {
    Above above{ .node = parentOf(scene, node) };
    for (std::optional<std::size_t> each = above.node; each; each = parentOf(scene, *each)) {
        if (const auto found = joints.find(*each); found != joints.end()) {
            above.joint = found->second;
            return above;
        }
        above.between = scene.nodes[*each].placement.matrix() * above.between;
    }
    return above;
}

/**
 * Why a figure's joints are not nodes of a scene, or nothing when each is one of its own.
 *
 * @param known gains the joint of each node
 **/
std::optional<std::string> unplaced(const Scene& scene, const figure::Figure& figure, const std::set<std::size_t>& taken, std::map<std::size_t, std::uint16_t>* known) {
    const std::vector<rig::Joint>& joints = figure.rig.joints;
    if (joints.empty()) {
        return "it has no joints";
    }
    if (figure.joints.size() != joints.size()) {
        return "its joints do not each have a node";
    }
    for (std::size_t joint = 0; joint < joints.size(); joint++) {
        const std::size_t node = figure.joints[joint];
        const std::string named = "its joint " + joints[joint].name;
        if (node >= scene.nodes.size()) {
            return named + " has no node in the scene";
        }
        if (!finite(joints[joint])) {
            return named + " is placed by a number that is not finite";
        }
        if (taken.contains(node) || !known->emplace(node, static_cast<std::uint16_t>(joint)).second) {
            return named + " has a node that is another joint's";
        }
    }
    return std::nullopt;
}

/**
 * A node placed as its joint is at the setup pose, which keeps the node's depth.
 **/
v3d::type::Transform posed(const rig::Joint& joint, v3d::type::Transform node) {
    node.position = glm::vec3(joint.translation, node.position.z);
    node.rotation = glm::angleAxis(joint.rotation, glm::vec3(0.0F, 0.0F, 1.0F));
    node.scale = glm::vec3(joint.scale, node.scale.z);
    return node;
}

};  // namespace

std::expected<Setup, v3d::type::Failure> Setup::of(const Scene& scene, const figure::Figure& figure, const std::set<std::size_t>& taken) {
    const std::vector<rig::Joint>& joints = figure.rig.joints;
    std::map<std::size_t, std::uint16_t> known;
    if (const std::optional<std::string> why = unplaced(scene, figure, taken, &known)) {
        return v3d::type::fail(*why);
    }
    Setup made;
    made.nodes = figure.joints;
    rig::world(figure.rig, rig::rest(figure.rig), &made.setup);
    bool spaced = false;
    for (std::size_t joint = 0; joint < joints.size(); joint++) {
        const Above above = aboveOf(scene, made.nodes[joint], known);
        const std::int32_t parent = joints[joint].parent;
        const std::string named = "its joint " + joints[joint].name;
        if ((above.joint ? static_cast<std::int32_t>(*above.joint) : -1) != parent || parent >= static_cast<std::int32_t>(joint)) {
            return v3d::type::fail(named + " does not stand beneath the node of its parent");
        }
        if (!above.joint) {
            if (spaced && above.node != made.space) {
                return v3d::type::fail("its root joints are not children of one node");
            }
            made.space = above.node;
            spaced = true;
        }
        const Node& node = scene.nodes[made.nodes[joint]];
        const bool direct = above.joint ? above.node == made.nodes[*above.joint] : true;
        const v3d::type::Transform local = direct ? posed(joints[joint], node.placement) : node.placement;
        const glm::mat4 held = above.joint ? made.placed[*above.joint] * above.between : glm::mat4(1.0F);
        made.direct.push_back(direct);
        made.placed.push_back(held * local.matrix());
    }
    for (std::optional<std::size_t> each = made.space; each; each = parentOf(scene, *each)) {
        made.hidden = made.hidden || !scene.nodes[*each].visible;
    }
    return made;
}

bool Setup::sized(std::uint16_t joint) const {
    return std::abs(glm::determinant(setup[joint])) > NO_SIZE;
}

glm::mat4 Setup::inverseBind(std::uint16_t joint, const glm::mat3& bind) const {
    if (!sized(joint) || std::abs(glm::determinant(placed[joint])) <= NO_SIZE) {
        return raised(bind);
    }
    return glm::inverse(placed[joint]) * raised(setup[joint] * bind);
}

};  // namespace v3d::interchange::rig::write::internal
