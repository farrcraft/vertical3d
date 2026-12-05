/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Primitives.h"

#include <api/type/Failure.h>

#include <cmath>
#include <expected>
#include <stdexcept>
#include <vector>

#include "BRep.h"
#include "BuildOptions.h"
#include "Builder.h"
#include "Built.h"
#include "Polygons.h"

#include <boost/shared_ptr.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep {

namespace {

/**
 * How many segments a round primitive is approximated by.
 **/
const unsigned int sides = 8;

/**
 * A ring of points about the y axis, at a given height.
 **/
std::vector<glm::vec3> ring(float radius, float height) {
    const float delta = glm::two_pi<float>() / static_cast<float>(sides);
    std::vector<glm::vec3> points;
    for (unsigned int index = 0; index < sides; index++) {
        const float angle = delta * static_cast<float>(index);
        points.push_back(glm::vec3(std::cos(angle) * radius, height, std::sin(angle) * radius));
    }
    return points;
}

/**
 * A mesh built from faces, each its points wound clockwise seen from outside. A point that two
 * faces share is one vertex.
 *
 * @throws std::logic_error when build() refuses the faces, which a primitive never gives it
 **/
boost::shared_ptr<BRep> built(const std::vector<std::vector<glm::vec3>>& faces) {
    const std::expected<Built, v3d::type::Failure> made = build(Polygons::of(faces), BuildOptions{});
    if (!made) {
        throw std::logic_error("a primitive's faces were refused: " + made.error().describe());
    }
    return made->mesh;
}

};  // namespace

/**
 **/
boost::shared_ptr<BRep> cube() {
    const float half = 0.5F;
    return built({
        // front
        { glm::vec3(-half, -half, -half), glm::vec3(half, -half, -half), glm::vec3(half, half, -half), glm::vec3(-half, half, -half) },
        // right
        { glm::vec3(half, -half, -half), glm::vec3(half, -half, half), glm::vec3(half, half, half), glm::vec3(half, half, -half) },
        // top
        { glm::vec3(-half, half, -half), glm::vec3(half, half, -half), glm::vec3(half, half, half), glm::vec3(-half, half, half) },
        // left
        { glm::vec3(-half, -half, half), glm::vec3(-half, -half, -half), glm::vec3(-half, half, -half), glm::vec3(-half, half, half) },
        // back
        { glm::vec3(half, -half, half), glm::vec3(-half, -half, half), glm::vec3(-half, half, half), glm::vec3(half, half, half) },
        // bottom
        { glm::vec3(half, -half, -half), glm::vec3(-half, -half, -half), glm::vec3(-half, -half, half), glm::vec3(half, -half, half) },
    });
}

/**
 **/
boost::shared_ptr<BRep> plane() {
    const float half = 0.5F;
    return built({ { glm::vec3(-half, 0.0F, -half), glm::vec3(half, 0.0F, -half), glm::vec3(half, 0.0F, half), glm::vec3(-half, 0.0F, half) } });
}

/**
 **/
boost::shared_ptr<BRep> cone() {
    const float radius = 0.5F;
    const float half = 0.5F;
    const std::vector<glm::vec3> base = ring(radius, -half);
    const glm::vec3 apex(0.0F, half, 0.0F);

    std::vector<std::vector<glm::vec3>> faces;
    faces.reserve(sides);
    for (unsigned int index = 0; index < sides; index++) {
        faces.push_back({ base[index], base[(index + 1) % sides], apex });
    }
    return built(faces);
}

/**
 **/
boost::shared_ptr<BRep> cylinder() {
    const float radius = 0.5F;
    const float half = 0.5F;
    const std::vector<glm::vec3> bottom = ring(radius, -half);
    const std::vector<glm::vec3> top = ring(radius, half);

    std::vector<std::vector<glm::vec3>> faces;
    faces.reserve(sides);
    for (unsigned int index = 0; index < sides; index++) {
        const unsigned int next = (index + 1) % sides;
        faces.push_back({ bottom[index], bottom[next], top[next], top[index] });
    }
    return built(faces);
}

};  // namespace v3d::brep
