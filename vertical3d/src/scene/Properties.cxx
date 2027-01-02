/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Properties.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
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

/**
 * A 2D joint's own numbers. A pose with none reads as zero, and is not written to.
 **/
constexpr Pose::Property FLAT[] = {
    { .path = "translation.x", .field = "translation", .element = 0, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.translation.x : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.translation.x = value;
            }
        } },
    { .path = "translation.y", .field = "translation", .element = 1, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.translation.y : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.translation.y = value;
            }
        } },
    { .path = "rotation", .field = "rotation", .element = 0, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.rotation : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.rotation = value;
            }
        } },
    { .path = "scale.x", .field = "scale", .element = 0, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.scale.x : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.scale.x = value;
            }
        } },
    { .path = "scale.y", .field = "scale", .element = 1, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.scale.y : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.scale.y = value;
            }
        } },
    { .path = "shear.x", .field = "shear", .element = 0, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.shear.x : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.shear.x = value;
            }
        } },
    { .path = "shear.y", .field = "shear", .element = 1, .read = [](const Pose& pose) { return pose.flat ? pose.flat->own.shear.y : 0.0F; },
        .write = [](Pose* pose, float value) {
            if (pose->flat) {
                pose->flat->own.shear.y = value;
            }
        } },
};

const char* const AXES[3] = { "x", "y", "z" };

/**
 * A whole turn, in degrees.
 **/
constexpr float TURN = 360.0F;

/**
 * How much closer, in degrees, one reading of a rotation has to be than another to be taken for it.
 * Rounding moves an angle by far less.
 **/
constexpr float CLOSER = 0.01F;

/**
 * The axes an order turns about, first to last, each 0 for x, 1 for y and 2 for z.
 **/
using Turns = std::array<glm::length_t, 3>;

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
 * An angle moved by whole turns to be as close to near as it can. Of the two half a turn from it,
 * the lesser is taken.
 **/
float closest(float angle, float near) {
    return angle + (std::ceil(((near - angle - CLOSER) / TURN) - 0.5F) * TURN);
}

Turns turns(item::Item::Order order) {
    switch (order) {
        case item::Item::Order::XYZ:
            break;
        case item::Item::Order::XZY:
            return { 0, 2, 1 };
        case item::Item::Order::YXZ:
            return { 1, 0, 2 };
        case item::Item::Order::YZX:
            return { 1, 2, 0 };
        case item::Item::Order::ZXY:
            return { 2, 0, 1 };
        case item::Item::Order::ZYX:
            return { 2, 1, 0 };
    }
    return { 0, 1, 2 };
}

/**
 * Whether the axes come in the order x, y, z, or a cyclic turn of it: yzx or zxy.
 **/
bool cyclic(const Turns& axes) {
    return (axes[0] + 1) % 3 == axes[1];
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
        case item::Item::Kind::Joint2D:
            return FLAT;
        case item::Item::Kind::Mesh:
        case item::Item::Kind::Group:
        case item::Item::Kind::Curve:
        case item::Item::Kind::Joint:
        case item::Item::Kind::Figure:
        case item::Item::Kind::Lattice:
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
    static const std::vector<std::string> flat = with({}, FLAT);
    switch (kind) {
        case item::Item::Kind::Camera:
            return camera;
        case item::Item::Kind::Light:
            return light;
        case item::Item::Kind::Joint2D:
            return flat;
        case item::Item::Kind::Mesh:
        case item::Item::Kind::Group:
        case item::Item::Kind::Curve:
        case item::Item::Kind::Joint:
        case item::Item::Kind::Figure:
        case item::Item::Kind::Lattice:
            break;
    }
    return plain;
}

/**
 **/
std::vector<std::string> properties(const item::Item& item) {
    std::vector<std::string> paths = properties(item.kind());
    if (item.kind() == item::Item::Kind::Mesh) {
        for (const auto& [path, number] : static_cast<const item::Mesh&>(item).deformers().numbers()) {
            paths.push_back(path);
        }
    } else if (item.kind() == item::Item::Kind::Lattice) {
        const std::size_t points = static_cast<const item::lattice::Lattice&>(item).cage().size();
        for (std::size_t point = 0; point < points; point++) {
            for (int axis = 0; axis < 3; axis++) {
                paths.push_back(item::lattice::Cage::path({ .point = point, .axis = axis }));
            }
        }
    }
    for (const auto& [path, number] : item.constraints()) {
        paths.push_back(path);
    }
    return paths;
}

/**
 **/
bool declares(const item::Item& item, const std::string& path) {
    if (item.constraints().contains(path)) {
        return true;
    }
    if (item.kind() == item::Item::Kind::Lattice) {
        // a lattice has thousands of paths, and each is one its path alone can tell
        const std::optional<item::lattice::Cage::Part> part = item::lattice::Cage::partAt(path);
        if (part) {
            return part->point < static_cast<const item::lattice::Lattice&>(item).cage().size();
        }
        const std::vector<std::string>& placed = properties(item.kind());
        return std::ranges::find(placed, path) != placed.end();
    }
    const std::vector<std::string> paths = properties(item);
    return std::find(paths.begin(), paths.end(), path) != paths.end();
}

/**
 **/
v3d::type::Transform Pose::stands() const {
    if (flat) {
        const item::flat::Placement stood = flat->stands();
        return { .position = glm::vec3(stood.translation, 0.0F), .rotation = glm::angleAxis(glm::radians(stood.rotation), glm::vec3(0.0F, 0.0F, 1.0F)),
            .scale = glm::vec3(stood.scale, 1.0F) };
    }
    return rest ? item::posed(*rest, placement) : placement;
}

/**
 **/
Pose pose(const item::Item& item) {
    Pose found{ .placement = item.placement(), .order = item.order(), .constraints = item.constraints() };
    if (item.kind() == item::Item::Kind::Camera) {
        found.lens = static_cast<const item::Camera&>(item).lens();
    } else if (item.kind() == item::Item::Kind::Light) {
        found.emission = static_cast<const item::Light&>(item).emission();
    } else if (item.kind() == item::Item::Kind::Joint) {
        found.rest = static_cast<const item::Joint&>(item).rest();
    } else if (item.kind() == item::Item::Kind::Joint2D) {
        found.flat = static_cast<const item::flat::Joint&>(item).pose();
    } else if (item.kind() == item::Item::Kind::Lattice) {
        found.cage = static_cast<const item::lattice::Lattice&>(item).cage();
    } else if (item.kind() == item::Item::Kind::Mesh) {
        for (const auto& [path, number] : static_cast<const item::Mesh&>(item).deformers().numbers()) {
            found.deformers.push_back({ .path = path, .value = number });
        }
    }
    return found;
}

/**
 **/
deform::Stack deformers(const item::Mesh& mesh, const Pose& pose) {
    deform::Stack stack = mesh.deformers();
    for (const Pose::Setting& setting : pose.deformers) {
        stack.set(setting.path, setting.value);
    }
    return stack;
}

/**
 **/
item::Item::Numbers constraints(const item::Item& item, const Pose& pose) {
    item::Item::Numbers numbers = item.constraints();
    for (auto& [path, number] : numbers) {
        const auto found = pose.constraints.find(path);
        number.value = found == pose.constraints.end() ? number.value : found->second.value;
    }
    return numbers;
}

/**
 **/
item::Item::Numbers clamped(item::Item::Numbers numbers) {
    for (auto& [path, number] : numbers) {
        number.value = std::clamp(number.value, number.minimum, number.maximum);
    }
    return numbers;
}

/**
 **/
bool valid(const item::Item& item, const Pose& pose) {
    const bool constrained = std::ranges::all_of(pose.constraints, [](const auto& held) {
        const item::Item::Number& number = held.second;
        return std::isfinite(number.value) && number.value >= number.minimum && number.value <= number.maximum;
    });
    return constrained && pose.lens.valid() && pose.emission.valid() && (!pose.cage || pose.cage->valid()) &&
        (item.kind() != item::Item::Kind::Mesh || deformers(static_cast<const item::Mesh&>(item), pose).valid());
}

/**
 **/
std::map<std::string, float> values(item::Item::Kind kind, const Pose& pose, const glm::vec3& near) {
    std::map<std::string, float> found;
    if (kind != item::Item::Kind::Joint2D) {
        const glm::vec3 rotation = eulerNear(pose.placement.rotation, near, pose.order);
        for (int axis = 0; axis < 3; axis++) {
            found[std::string("translation.") + AXES[axis]] = pose.placement.position[axis];
            found[std::string("rotation.") + AXES[axis]] = rotation[axis];
            found[std::string("scale.") + AXES[axis]] = pose.placement.scale[axis];
        }
    }
    for (const Pose::Property& property : added(kind)) {
        found[property.path] = property.read(pose);
    }
    for (const Pose::Setting& setting : pose.deformers) {
        found[setting.path] = setting.value;
    }
    for (std::size_t point = 0; pose.cage && point < pose.cage->size(); point++) {
        for (int axis = 0; axis < 3; axis++) {
            found[item::lattice::Cage::path({ .point = point, .axis = axis })] = pose.cage->offset(point)[axis];
        }
    }
    for (const auto& [path, number] : pose.constraints) {
        found[path] = number.value;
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
    const bool placed = kind != item::Item::Kind::Joint2D;
    for (int axis = 0; placed && axis < 3; axis++) {
        placement.position[axis] = either(values, std::string("translation.") + AXES[axis], placement.position[axis]);
        placement.scale[axis] = either(values, std::string("scale.") + AXES[axis], placement.scale[axis]);
    }
    if (placed && any(values, "rotation.")) {
        glm::vec3 rotation = eulerNear(placement.rotation, glm::vec3(0.0F), pose.order);
        for (int axis = 0; axis < 3; axis++) {
            rotation[axis] = either(values, std::string("rotation.") + AXES[axis], rotation[axis]);
        }
        placement.rotation = fromEuler(rotation, pose.order);
    }
    for (const Pose::Property& property : added(kind)) {
        const auto found = values.find(property.path);
        if (found != values.end()) {
            property.write(&pose, found->second);
        }
    }
    for (Pose::Setting& setting : pose.deformers) {
        setting.value = either(values, setting.path, setting.value);
    }
    for (auto& [path, number] : pose.constraints) {
        number.value = either(values, path, number.value);
    }
    if (pose.cage) {
        // the values given are read, and not every point's path, since few points are often named
        for (const auto& [path, value] : values) {
            const std::optional<item::lattice::Cage::Part> part = item::lattice::Cage::partAt(path);
            if (part && part->point < pose.cage->size()) {
                glm::vec3 offset = pose.cage->offset(part->point);
                offset[part->axis] = value;
                pose.cage->offset(part->point, offset);
            }
        }
    }
    return pose;
}

/**
 **/
glm::quat fromEuler(const glm::vec3& degrees, item::Item::Order order) {
    const glm::vec3 radians = glm::radians(degrees);
    const auto about = [&radians](glm::length_t axis) {
        glm::vec3 line(0.0F);
        line[axis] = 1.0F;
        return glm::angleAxis(radians[axis], line);
    };
    const Turns axes = turns(order);
    return glm::normalize(about(axes[2]) * about(axes[1]) * about(axes[0]));
}

/**
 **/
glm::vec3 eulerNear(const glm::quat& rotation, const glm::vec3& near, item::Item::Order order) {
    // the matrix is the last turn times the middle times the first, indexed by column and then
    // row. The sine of the middle angle is in the last axis's row of the first axis's column,
    // and the first angle comes from the rest of that row. An order that is not a cyclic turn
    // of x, y and z flips the signs of the sines it reads
    const Turns axes = turns(order);
    const glm::length_t first = axes[0];
    const glm::length_t middle = axes[1];
    const glm::length_t last = axes[2];
    const float sign = cyclic(axes) ? 1.0F : -1.0F;
    const glm::quat unit = glm::normalize(rotation);
    const glm::mat3 matrix = glm::mat3_cast(unit);
    const float sine = -sign * matrix[first][last];
    const float cosine = std::hypot(matrix[middle][last], matrix[last][last]);
    glm::vec3 radians(0.0F);
    radians[middle] = std::atan2(sine, cosine);
    // at a quarter turn about the middle axis, the first and last turn about the same line, so
    // the first takes the whole of it and the last is 0. Rounding leaves the cosine of a quarter
    // turn some way off 0, and never as far as this
    constexpr float locked = 1.0e-5F;
    if (cosine > locked) {
        radians[first] = std::atan2(sign * matrix[middle][last], matrix[last][last]);
    } else {
        radians[first] = std::atan2(-sign * matrix[last][middle], matrix[middle][middle]);
    }
    // the last angle is what is left once the first and middle turns are taken away, so the
    // three angles give the rotation back however close it is to a quarter turn
    const auto about = [](float angle, glm::length_t axis) {
        glm::vec3 line(0.0F);
        line[axis] = 1.0F;
        return glm::angleAxis(angle, line);
    };
    const glm::quat left = unit * glm::inverse(about(radians[middle], middle) * about(radians[first], first));
    radians[last] = 2.0F * std::atan2(glm::vec3(left.x, left.y, left.z)[last], left.w);
    const glm::vec3 read = glm::degrees(radians);
    // the same rotation is given by half a turn more about the first and last axes, with the
    // middle one mirrored
    glm::vec3 mirrored = read + glm::vec3(TURN / 2.0F);
    mirrored[middle] = (TURN / 2.0F) - read[middle];
    const auto nearest = [&near](const glm::vec3& angles) {
        return glm::vec3(closest(angles.x, near.x), closest(angles.y, near.y), closest(angles.z, near.z));
    };
    const glm::vec3 one = nearest(read);
    const glm::vec3 two = nearest(mirrored);
    const auto distance = [&near](const glm::vec3& angles) {
        const glm::vec3 apart = glm::abs(angles - near);
        return apart.x + apart.y + apart.z;
    };
    // often both are as close, such as (180, 90, 0) and (0, 90, 180) to zero
    return distance(two) + CLOSER < distance(one) ? two : one;
}

};  // namespace v3d::editor::scene
