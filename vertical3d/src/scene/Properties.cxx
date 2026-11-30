/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Properties.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <glm/common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/quaternion_trigonometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene {

namespace {

constexpr Pose::Property LENS[] = {
    { .path = "lens.fov", .field = "fov", .element = 0, .read = [](const Pose& pose) { return pose.lens.fov; },
        .write = [](Pose* pose, float value) { pose->lens.fov = value; } },
    { .path = "lens.extent", .field = "extent", .element = 0, .read = [](const Pose& pose) { return pose.lens.extent; },
        .write = [](Pose* pose, float value) { pose->lens.extent = value; } },
    { .path = "lens.near", .field = "clipping", .element = 0, .read = [](const Pose& pose) { return pose.lens.clipping.x; },
        .write = [](Pose* pose, float value) { pose->lens.clipping.x = value; } },
    { .path = "lens.far", .field = "clipping", .element = 1, .read = [](const Pose& pose) { return pose.lens.clipping.y; },
        .write = [](Pose* pose, float value) { pose->lens.clipping.y = value; } },
};

constexpr Pose::Property EMISSION[] = {
    { .path = "emission.intensity", .field = "intensity", .element = 0, .read = [](const Pose& pose) { return pose.emission.intensity; },
        .write = [](Pose* pose, float value) { pose->emission.intensity = value; } },
    { .path = "emission.red", .field = "colour", .element = 0, .read = [](const Pose& pose) { return pose.emission.colour.r; },
        .write = [](Pose* pose, float value) { pose->emission.colour.r = value; } },
    { .path = "emission.green", .field = "colour", .element = 1, .read = [](const Pose& pose) { return pose.emission.colour.g; },
        .write = [](Pose* pose, float value) { pose->emission.colour.g = value; } },
    { .path = "emission.blue", .field = "colour", .element = 2, .read = [](const Pose& pose) { return pose.emission.colour.b; },
        .write = [](Pose* pose, float value) { pose->emission.colour.b = value; } },
    { .path = "emission.cone", .field = "cone", .element = 0, .read = [](const Pose& pose) { return pose.emission.cone; },
        .write = [](Pose* pose, float value) { pose->emission.cone = value; } },
    { .path = "emission.delta", .field = "delta", .element = 0, .read = [](const Pose& pose) { return pose.emission.delta; },
        .write = [](Pose* pose, float value) { pose->emission.delta = value; } },
};

const char* const AXES[3] = { "x", "y", "z" };

/**
 * A whole turn, in degrees.
 **/
constexpr float TURN = 360.0F;

std::vector<std::string> placement() {
    std::vector<std::string> paths;
    for (const char* group : { "translation.", "rotation.", "scale." }) {
        for (const char* axis : AXES) {
            paths.push_back(std::string(group) + axis);
        }
    }
    return paths;
}

std::vector<std::string> with(std::vector<std::string> paths, std::span<const Pose::Property> more) {
    for (const Pose::Property& property : more) {
        paths.emplace_back(property.path);
    }
    return paths;
}

/**
 * An angle moved by whole turns to be as close to near as it can.
 **/
float closest(float angle, float near) {
    return angle + (std::round((near - angle) / TURN) * TURN);
}

/**
 * Look up one value, or keep the one given.
 **/
float either(const std::map<std::string, float>& values, const std::string& path, float otherwise) {
    const auto found = values.find(path);
    return found == values.end() ? otherwise : found->second;
}

/**
 * Whether any of the values is in a group, such as "lens.".
 **/
bool any(const std::map<std::string, float>& values, const std::string& group) {
    return std::any_of(values.begin(), values.end(),
        [&group](const auto& value) { return value.first.starts_with(group); });
}

};  // namespace

/**
 **/
std::span<const Pose::Property> added(item::Item::Kind kind) {
    switch (kind) {
        case item::Item::Kind::Camera:
            return LENS;
        case item::Item::Kind::Light:
            return EMISSION;
        case item::Item::Kind::Mesh:
        case item::Item::Kind::Group:
        case item::Item::Kind::Curve:
            break;
    }
    return {};
}

/**
 **/
const std::vector<std::string>& properties(item::Item::Kind kind) {
    static const std::vector<std::string> plain = placement();
    static const std::vector<std::string> camera = with(placement(), LENS);
    static const std::vector<std::string> light = with(placement(), EMISSION);
    switch (kind) {
        case item::Item::Kind::Camera:
            return camera;
        case item::Item::Kind::Light:
            return light;
        case item::Item::Kind::Mesh:
        case item::Item::Kind::Group:
        case item::Item::Kind::Curve:
            break;
    }
    return plain;
}

/**
 **/
bool declares(item::Item::Kind kind, const std::string& path) {
    const std::vector<std::string>& paths = properties(kind);
    return std::find(paths.begin(), paths.end(), path) != paths.end();
}

/**
 **/
Pose pose(const item::Item& item) {
    Pose found{ .placement = item.placement() };
    if (item.kind() == item::Item::Kind::Camera) {
        found.lens = static_cast<const item::Camera&>(item).lens();
    } else if (item.kind() == item::Item::Kind::Light) {
        found.emission = static_cast<const item::Light&>(item).emission();
    }
    return found;
}

/**
 **/
std::map<std::string, float> values(item::Item::Kind kind, const Pose& pose, const glm::vec3& near) {
    std::map<std::string, float> found;
    const glm::vec3 rotation = eulerNear(pose.placement.rotation, near);
    for (int axis = 0; axis < 3; axis++) {
        found[std::string("translation.") + AXES[axis]] = pose.placement.position[axis];
        found[std::string("rotation.") + AXES[axis]] = rotation[axis];
        found[std::string("scale.") + AXES[axis]] = pose.placement.scale[axis];
    }
    for (const Pose::Property& property : added(kind)) {
        found[property.path] = property.read(pose);
    }
    return found;
}

/**
 **/
std::map<std::string, float> values(const item::Item& item, const glm::vec3& near) {
    return values(item.kind(), pose(item), near);
}

/**
 **/
std::set<std::string> changed(const std::map<std::string, float>& first, const std::map<std::string, float>& second) {
    std::set<std::string> found;
    bool turned = false;
    for (const auto& [path, value] : second) {
        const auto was = first.find(path);
        if (was == first.end() || was->second != value) {
            found.insert(path);
            turned = turned || path.starts_with("rotation.");
        }
    }
    if (turned) {
        found.insert({ "rotation.x", "rotation.y", "rotation.z" });
    }
    return found;
}

/**
 **/
Pose posed(item::Item::Kind kind, Pose pose, const std::map<std::string, float>& values) {
    // each part is set only when a value names it, so a part no value names is not touched
    v3d::type::Transform& placement = pose.placement;
    for (int axis = 0; axis < 3; axis++) {
        placement.position[axis] = either(values, std::string("translation.") + AXES[axis], placement.position[axis]);
        placement.scale[axis] = either(values, std::string("scale.") + AXES[axis], placement.scale[axis]);
    }
    if (any(values, "rotation.")) {
        glm::vec3 rotation = eulerNear(placement.rotation, glm::vec3(0.0F));
        for (int axis = 0; axis < 3; axis++) {
            rotation[axis] = either(values, std::string("rotation.") + AXES[axis], rotation[axis]);
        }
        placement.rotation = fromEuler(rotation);
    }
    for (const Pose::Property& property : added(kind)) {
        const auto found = values.find(property.path);
        if (found != values.end()) {
            property.write(&pose, found->second);
        }
    }
    return pose;
}

/**
 **/
glm::quat fromEuler(const glm::vec3& degrees) {
    const glm::vec3 radians = glm::radians(degrees);
    return glm::normalize(glm::angleAxis(radians.z, glm::vec3(0.0F, 0.0F, 1.0F)) *
        glm::angleAxis(radians.y, glm::vec3(0.0F, 1.0F, 0.0F)) *
        glm::angleAxis(radians.x, glm::vec3(1.0F, 0.0F, 0.0F)));
}

/**
 **/
glm::vec3 eulerNear(const glm::quat& rotation, const glm::vec3& near) {
    // the matrix is z times y times x, read by column. The y angle comes from the sine in the
    // third row of the first column, and the other two from the rest of that row and column
    const glm::mat3 matrix = glm::mat3_cast(glm::normalize(rotation));
    const float sine = glm::clamp(-matrix[0][2], -1.0F, 1.0F);
    const float y = std::asin(sine);
    float x = 0.0F;
    float z = 0.0F;
    // close to a quarter turn about y, x and z turn about the same axis, so z is taken as 0
    constexpr float locked = 0.99999F;
    if (std::fabs(sine) < locked) {
        x = std::atan2(matrix[1][2], matrix[2][2]);
        z = std::atan2(matrix[0][1], matrix[0][0]);
    } else {
        x = std::atan2(-matrix[2][1], matrix[1][1]);
    }
    const glm::vec3 first = glm::degrees(glm::vec3(x, y, z));
    // the same rotation is given by half a turn more about x and z, with y mirrored
    const glm::vec3 second(first.x + (TURN / 2.0F), (TURN / 2.0F) - first.y, first.z + (TURN / 2.0F));
    const auto nearest = [&near](const glm::vec3& angles) {
        return glm::vec3(closest(angles.x, near.x), closest(angles.y, near.y), closest(angles.z, near.z));
    };
    const glm::vec3 one = nearest(first);
    const glm::vec3 two = nearest(second);
    const auto distance = [&near](const glm::vec3& angles) {
        const glm::vec3 apart = glm::abs(angles - near);
        return apart.x + apart.y + apart.z;
    };
    return distance(two) < distance(one) ? two : one;
}

};  // namespace v3d::editor::scene
