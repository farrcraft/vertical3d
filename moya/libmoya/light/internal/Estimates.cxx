/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/light/internal/Estimates.h>

#include <moya/libmoya/kernel/bsdf/AtSurface.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/spectrum/Acescg.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/light/Shading.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::light::internal {

namespace {

/** A third, a sixth and two thirds: the weights of a triangle's centre and of points round it. **/
constexpr float kThird = 1.0F / 3.0F;
constexpr float kSixth = 1.0F / 6.0F;
constexpr float kTwoThirds = 2.0F / 3.0F;

/** The weights of the second and third corners at each point a triangle is estimated at. **/
constexpr std::array<glm::vec2, 4> kPoints { glm::vec2 { kThird, kThird }, glm::vec2 { kSixth, kSixth }, glm::vec2 { kTwoThirds, kSixth }, glm::vec2 { kSixth, kTwoThirds } };

/**
 * The luminance of what a triangle's material emits at a point of it, by the weights of its
 * second and third corners, shaded as a hit from along the triangle's normal in the world.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the triangle, then the time
float luminanceAt(const Shading & shading, const kernel::light::Light & light, std::uint32_t triangle, float time, const glm::vec2 & weights) {
    glm::mat4 toWorld { 1.0F };
    std::uint32_t placed = 0;
    std::uint32_t material = 0;
    if (!shading.surfaces.chainAt(light.chain, light.depth, time, toWorld, placed, material)) {
        return 0.0F;
    }
    glm::vec3 corners[3];
    shading.surfaces.corners(placed, triangle, time, corners);
    for (glm::vec3 & corner : corners) {
        corner = glm::vec3(toWorld * glm::vec4(corner, 1.0F));
    }
    const glm::vec3 across = glm::cross(corners[1] - corners[0], corners[2] - corners[0]);
    if (!(glm::dot(across, across) > 0.0F)) {
        return 0.0F;
    }
    const glm::vec3 normal = glm::normalize(across);
    const glm::vec3 at = corners[0] + (weights.x * (corners[1] - corners[0])) + (weights.y * (corners[2] - corners[0]));
    kernel::geometry::Hit hit;
    hit.distance = 1.0F;
    hit.primitive = triangle;
    hit.uv = weights;
    hit.time = time;
    hit.depth = light.depth;
    for (std::uint32_t level = 0; level < light.depth && level < kernel::geometry::kInstanceDepth; ++level) {
        hit.instances[level] = light.chain[level];
    }
    kernel::geometry::Ray ray;
    ray.origin = at + normal;
    ray.direction = -normal;
    ray.time = time;
    const kernel::surface::ShadingPoint point = shading.surfaces.at(hit, ray);
    if (!point.found()) {
        return 0.0F;
    }
    return std::fmax(kernel::spectrum::acescgToXyz(kernel::bsdf::emittedColour(shading.surfaces, shading.textures, point)).y, 0.0F);
}

};  // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the count, then the time
std::vector<float> estimates(const Shading & shading, const kernel::light::Light & light, std::uint32_t count, float time) {
    std::vector<float> out;
    out.reserve(count);
    for (std::uint32_t triangle = 0; triangle < count; ++triangle) {
        float sum = 0.0F;
        for (const glm::vec2 & weights : kPoints) {
            sum += luminanceAt(shading, light, triangle, time, weights);
        }
        out.push_back(sum / static_cast<float>(kPoints.size()));
    }
    return out;
}

std::vector<float> weighed(const std::vector<float> & areas, const std::vector<float> & estimates) {
    double area = 0.0;
    double emitted = 0.0;
    for (std::size_t i = 0; i < areas.size(); ++i) {
        area += areas[i];
        emitted += static_cast<double>(areas[i]) * estimates[i];
    }
    if (!(emitted > 0.0) || !(area > 0.0)) {
        return std::vector<float>(areas.size(), 1.0F);
    }
    const auto floor = static_cast<float>(kEstimateFloor * (emitted / area));
    std::vector<float> out;
    out.reserve(areas.size());
    for (const float estimate : estimates) {
        out.push_back(std::fmax(estimate, floor));
    }
    return out;
}

};  // namespace v3d::moya::light::internal
