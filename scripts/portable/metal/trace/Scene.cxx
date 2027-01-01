/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/geometry/primitive/Shear.h>
#include <moya/libmoya/kernel/geometry/primitive/Triangle.h>
#include <moya/libmoya/kernel/geometry/primitive/TriangleHit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <scripts/portable/metal/trace/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>

namespace v3d::trial {

namespace {

/** How many rays there are across and down. **/
constexpr int kSide = 1024;

glm::vec3 vertexAt(int column, int row, int side, float lift) {
    const float x = (2.0F * static_cast<float>(column) / static_cast<float>(side)) - 1.0F;
    const float y = (2.0F * static_cast<float>(row) / static_cast<float>(side)) - 1.0F;
    return glm::vec3 { x, y, lift * std::sin(7.0F * x) * std::cos(5.0F * y) };
}

/** A square of waves in x and y from -1 to 1, of two triangles for each cell. **/
void wave(Scene & scene, int side, const std::vector<float> & lifts) {
    for (const float lift : lifts) {
        std::vector<glm::vec3> key;
        for (int row = 0; row <= side; ++row) {
            for (int column = 0; column <= side; ++column) {
                key.push_back(vertexAt(column, row, side, lift));
            }
        }
        scene.keys.push_back(key);
    }
    for (int row = 0; row < side; ++row) {
        for (int column = 0; column < side; ++column) {
            const auto first = static_cast<std::uint32_t>((row * (side + 1)) + column);
            const auto above = first + static_cast<std::uint32_t>(side) + 1U;
            scene.triangles.emplace_back(first, first + 1U, above);
            scene.triangles.emplace_back(first + 1U, above + 1U, above);
        }
    }
}

glm::mat4 placed(const glm::vec3 & at, float turn, float size) {
    const glm::mat4 moved = glm::translate(glm::mat4(1.0F), at);
    const glm::mat4 turned = glm::rotate(moved, turn, glm::normalize(glm::vec3 { 0.3F, 1.0F, 0.2F }));
    return glm::scale(turned, glm::vec3 { size });
}

glm::mat4 between(const glm::mat4 & start, const glm::mat4 & end, float time) {
    return (start * (1.0F - time)) + (end * time);
}

glm::vec3 vectorOf(const float * values) {
    return glm::vec3 { values[0], values[1], values[2] };
}

};  // namespace

std::vector<std::string> Scene::names() {
    return { "mesh", "boxes", "cut", "nested", "instance-motion", "vertex-motion", "nested-motion" };
}

Scene Scene::make(const std::string & name) {
    Scene out;
    const std::vector<glm::mat4> four { placed({ -0.5F, -0.5F, 0.0F }, 0.2F, 0.45F), placed({ 0.5F, -0.5F, 0.3F }, -0.4F, 0.45F),
        placed({ -0.5F, 0.5F, -0.2F }, 0.6F, 0.45F), placed({ 0.5F, 0.5F, 0.1F }, 0.0F, 0.45F) };
    const std::vector<glm::mat4> moved { placed({ -0.3F, -0.5F, 0.0F }, 0.2F, 0.45F), placed({ 0.5F, -0.2F, 0.3F }, -0.1F, 0.45F),
        placed({ -0.5F, 0.5F, 0.4F }, 0.6F, 0.35F), placed({ 0.6F, 0.6F, 0.1F }, 0.5F, 0.45F) };
    const std::vector<glm::mat4> three { placed({ -0.4F, -0.3F, 0.0F }, 0.1F, 0.6F), placed({ 0.4F, -0.2F, 0.5F }, -0.5F, 0.55F), placed({ 0.0F, 0.5F, -0.4F }, 0.3F, 0.6F) };
    if (name == "mesh") {
        wave(out, 64, { 0.3F });
    } else if (name == "boxes") {
        for (int i = 0; i < 1000; ++i) {
            const float turn = 2.399963F * static_cast<float>(i);
            const float away = std::sqrt(static_cast<float>(i) / 1000.0F);
            out.spheres.emplace_back(away * std::cos(turn), away * std::sin(turn), 0.4F * std::sin(static_cast<float>(i)), 0.03F);
        }
    } else if (name == "cut") {
        wave(out, 32, { 0.3F });
        out.cut = true;
    } else if (name == "nested") {
        wave(out, 12, { 0.3F });
        out.innerStart = four;
        out.outer = three;
    } else if (name == "instance-motion") {
        wave(out, 24, { 0.3F });
        out.innerStart = four;
        out.innerEnd = moved;
    } else if (name == "vertex-motion") {
        wave(out, 32, { 0.3F, -0.1F, 0.5F });
    } else if (name == "nested-motion") {
        wave(out, 12, { 0.3F });
        out.innerStart = four;
        out.innerEnd = moved;
        out.outer = three;
    }
    for (int row = 0; row < kSide; ++row) {
        for (int column = 0; column < kSide; ++column) {
            const float x = (2.2F * (static_cast<float>(column) + 0.37F) / static_cast<float>(kSide)) - 1.1F;
            const float y = (2.2F * (static_cast<float>(row) + 0.61F) / static_cast<float>(kSide)) - 1.1F;
            const auto at = static_cast<std::uint32_t>((row * kSide) + column);
            out.rays.push_back(Ray { { 0.1F, -0.2F, 3.0F }, 0.0F, { x - 0.1F, y + 0.2F, -3.0F }, 100.0F, static_cast<float>((at * 37U) % 101U) / 100.0F });
        }
    }
    return out;
}

void Scene::meshHit(const Ray & ray, std::uint32_t outerId, std::uint32_t innerId, Hit & hit) const {
    glm::mat4 world(1.0F);
    if (!innerStart.empty()) {
        world = innerEnd.empty() ? innerStart[innerId] : between(innerStart[innerId], innerEnd[innerId], ray.time);
    }
    if (!outer.empty()) {
        world = outer[outerId] * world;
    }
    const glm::mat4 object = glm::inverse(world);
    v3d::moya::kernel::geometry::Ray local;
    local.origin = glm::vec3 { object * glm::vec4 { vectorOf(ray.origin), 1.0F } };
    local.direction = glm::vec3 { object * glm::vec4 { vectorOf(ray.direction), 0.0F } };
    const v3d::moya::kernel::geometry::primitive::Shear shear = v3d::moya::kernel::geometry::primitive::Shear::of(local);

    // the keys are even over the shutter, and each vertex moves in a line between two
    const float scaled = ray.time * static_cast<float>(keys.size() - 1U);
    const std::size_t from = keys.size() == 1U ? 0U : std::min(static_cast<std::size_t>(scaled), keys.size() - 2U);
    const std::size_t to = std::min(from + 1U, keys.size() - 1U);
    const float on = scaled - static_cast<float>(from);
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        glm::vec3 points[3];
        for (int corner = 0; corner < 3; ++corner) {
            const std::uint32_t vertex = triangles[i][corner];
            points[corner] = keys.size() == 1U ? keys[0][vertex] : (keys[from][vertex] * (1.0F - on)) + (keys[to][vertex] * on);
        }
        v3d::moya::kernel::geometry::primitive::TriangleHit met;
        const float end = hit.distance < 0.0F ? ray.end : hit.distance;
        if (!v3d::moya::kernel::geometry::primitive::intersectTriangle(shear, points[0], points[1], points[2], ray.start, end, met)) {
            continue;
        }
        if (cut && met.uv.x + met.uv.y > 0.5F) {
            continue;
        }
        hit = Hit { met.distance, static_cast<unsigned int>(i), outerId, innerId, { met.uv.x, met.uv.y } };
    }
}

void Scene::sphereHit(const Ray & ray, Hit & hit) const {
    const glm::vec3 direction = vectorOf(ray.direction);
    const float a = glm::dot(direction, direction);
    for (std::size_t i = 0; i < spheres.size(); ++i) {
        const glm::vec3 from = vectorOf(ray.origin) - glm::vec3 { spheres[i] };
        const float b = glm::dot(from, direction);
        // the distance of the line from the centre, which keeps its digits where the root is small
        const glm::vec3 nearest = from - (direction * (b / a));
        const float left = (spheres[i].w * spheres[i].w) - glm::dot(nearest, nearest);
        if (left < 0.0F) {
            continue;
        }
        const float distance = (-b / a) - std::sqrt(left / a);
        if (distance >= ray.start && distance < (hit.distance < 0.0F ? ray.end : hit.distance)) {
            hit = Hit { distance, static_cast<unsigned int>(i), 0U, 0U, { 0.0F, 0.0F } };
        }
    }
}

Hit Scene::nearest(const Ray & ray) const {
    Hit hit { -1.0F, 0U, 0U, 0U, { 0.0F, 0.0F } };
    if (!spheres.empty()) {
        sphereHit(ray, hit);
        return hit;
    }
    const std::size_t outers = std::max<std::size_t>(outer.size(), 1U);
    const std::size_t inners = std::max<std::size_t>(innerStart.size(), 1U);
    for (std::size_t outerId = 0; outerId < outers; ++outerId) {
        for (std::size_t innerId = 0; innerId < inners; ++innerId) {
            meshHit(ray, static_cast<std::uint32_t>(outerId), static_cast<std::uint32_t>(innerId), hit);
        }
    }
    return hit;
}

};  // namespace v3d::trial
