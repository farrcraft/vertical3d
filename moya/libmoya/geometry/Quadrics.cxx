/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/Quadrics.h>

#include <moya/libmoya/kernel/geometry/primitive/Quadric.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::geometry {

namespace {

/** A sampled value at a time, of which value(i) gives the i-th sample. **/
template <typename T, typename Value>
T sampledAt(const scene::Samples & samples, float time, const Value & value) {
    if (samples.times.size() < 2 || time <= samples.times.front()) {
        return value(0);
    }
    for (std::size_t sample = 0; sample + 1 < samples.times.size(); ++sample) {
        const float from = samples.times[sample];
        const float to = samples.times[sample + 1];
        if (time < to) {
            const float along = (time - from) / (to - from);
            return value(sample) + ((value(sample + 1) - value(sample)) * along);
        }
    }
    return value(samples.times.size() - 1);
}

};  // namespace

float numberAt(const scene::Samples & samples, float time) {
    return numberAt(samples, 0, time);
}

glm::vec3 pointOf(const scene::Samples & samples, float time) {
    return pointOf(samples, 0, time);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, then the time
float numberAt(const scene::Samples & samples, std::size_t index, float time) {
    return sampledAt<float>(samples, time, [&](std::size_t sample) {
        return samples.values[sample].floatArray()[index];
    });
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the index, then the time
glm::vec3 pointOf(const scene::Samples & samples, std::size_t index, float time) {
    return sampledAt<glm::vec3>(samples, time, [&](std::size_t sample) {
        return samples.values[sample].triple(index);
    });
}

kernel::geometry::primitive::Quadric quadricAt(const scene::Scene & scene, const scene::Handle & handle, float time) {
    const auto number = [&](const char * name) {
        return numberAt(scene.samples(handle, name), time);
    };
    using kernel::geometry::primitive::Shape;
    constexpr std::array<std::pair<std::string_view, Shape>, 7> kShapes { { { "sphere", Shape::Sphere }, { "cone", Shape::Cone }, { "cylinder", Shape::Cylinder },
        { "hyperboloid", Shape::Hyperboloid }, { "paraboloid", Shape::Paraboloid }, { "disk", Shape::Disk }, { "torus", Shape::Torus } } };
    const std::string & kind = scene.schema().kind(handle.kind).name;
    const auto shape = std::ranges::find(kShapes, std::string_view(kind), &std::pair<std::string_view, Shape>::first);
    if (shape == kShapes.end()) {
        throw std::invalid_argument("a " + kind + " is not one of RI's quadrics");
    }
    kernel::geometry::primitive::Quadric out;
    out.shape = shape->second;
    out.thetamax = glm::radians(number("thetamax"));
    switch (out.shape) {
        case Shape::Sphere:
        case Shape::Cylinder:
            out.radius = number("radius");
            out.zmin = number("zmin");
            out.zmax = number("zmax");
            break;
        case Shape::Cone:
        case Shape::Disk:
            out.radius = number("radius");
            out.height = number("height");
            break;
        case Shape::Paraboloid:
            out.radius = number("rmax");
            out.zmin = number("zmin");
            out.zmax = number("zmax");
            break;
        case Shape::Hyperboloid:
            out.point1 = pointOf(scene.samples(handle, "point1"), time);
            out.point2 = pointOf(scene.samples(handle, "point2"), time);
            break;
        case Shape::Torus:
            out.radius = number("majorRadius");
            out.minorRadius = number("minorRadius");
            out.phimin = glm::radians(number("phimin"));
            out.phimax = glm::radians(number("phimax"));
            break;
    }
    return out;
}

};  // namespace v3d::moya::geometry
