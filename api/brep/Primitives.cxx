/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Primitives.h"

#include <api/brep/internal/CubeFace.h>
#include <api/type/Failure.h>

#include <cmath>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

#include "Attributes.h"
#include "Layer.h"
#include "BRep.h"
#include "build/Builder.h"
#include "build/Built.h"
#include "build/Options.h"
#include "build/Polygons.h"

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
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
 * A mesh built from faces, each its points wound clockwise seen from outside, with a texture
 * coordinate for each of their corners. A point that two faces share is one vertex.
 *
 * @throws std::logic_error when build::mesh() refuses the faces, which a primitive never gives it
 **/
boost::shared_ptr<BRep> built(const std::vector<std::vector<glm::vec3>>& faces, const std::vector<std::vector<glm::vec2>>& uvs) {
    build::Polygons polygons = build::Polygons::of(faces);
    std::vector<glm::vec2> corners;
    for (const std::vector<glm::vec2>& face : uvs) {
        corners.insert(corners.end(), face.begin(), face.end());
    }
    polygons.corners.push_back(Layer{ .name = std::string(Attributes::UV), .domain = Domain::Corner, .type = Type::Uv, .values = corners });
    const std::expected<build::Built, v3d::type::Failure> made = build::mesh(polygons, build::Options{});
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
    const float cell = 0.25F;
    const glm::vec3 x(1.0F, 0.0F, 0.0F);
    const glm::vec3 y(0.0F, 1.0F, 0.0F);
    const glm::vec3 z(0.0F, 0.0F, 1.0F);
    // the cross is a column of front, top, back and bottom, with the sides beside the front.
    // Squares that touch in the cross share an edge of the cube
    const std::vector<internal::CubeFace> squares{
        // front
        { { glm::vec3(-half, -half, -half), glm::vec3(half, -half, -half), glm::vec3(half, half, -half), glm::vec3(-half, half, -half) },
            -x, y, glm::vec2(0.375F, 0.5F) },
        // right
        { { glm::vec3(half, -half, -half), glm::vec3(half, -half, half), glm::vec3(half, half, half), glm::vec3(half, half, -half) },
            -z, y, glm::vec2(0.125F, 0.5F) },
        // top
        { { glm::vec3(-half, half, -half), glm::vec3(half, half, -half), glm::vec3(half, half, half), glm::vec3(-half, half, half) },
            -x, z, glm::vec2(0.375F, 0.75F) },
        // left
        { { glm::vec3(-half, -half, half), glm::vec3(-half, -half, -half), glm::vec3(-half, half, -half), glm::vec3(-half, half, half) },
            z, y, glm::vec2(0.625F, 0.5F) },
        // back
        { { glm::vec3(half, -half, half), glm::vec3(-half, -half, half), glm::vec3(-half, half, half), glm::vec3(half, half, half) },
            -x, -y, glm::vec2(0.375F, 0.0F) },
        // bottom
        { { glm::vec3(half, -half, -half), glm::vec3(-half, -half, -half), glm::vec3(-half, -half, half), glm::vec3(half, -half, half) },
            -x, -z, glm::vec2(0.375F, 0.25F) },
    };
    std::vector<std::vector<glm::vec3>> faces;
    std::vector<std::vector<glm::vec2>> uvs;
    for (const internal::CubeFace& side : squares) {
        faces.push_back(side.points);
        std::vector<glm::vec2> face;
        face.reserve(side.points.size());
        for (const glm::vec3& point : side.points) {
            face.push_back(side.corner + cell * glm::vec2(glm::dot(point, side.right) + half, glm::dot(point, side.up) + half));
        }
        uvs.push_back(face);
    }
    return built(faces, uvs);
}

/**
 **/
boost::shared_ptr<BRep> plane() {
    const float half = 0.5F;
    // seen from above, x runs right and -z up
    return built({ { glm::vec3(-half, 0.0F, -half), glm::vec3(half, 0.0F, -half), glm::vec3(half, 0.0F, half), glm::vec3(-half, 0.0F, half) } },
        { { glm::vec2(0.0F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 0.0F) } });
}

/**
 **/
boost::shared_ptr<BRep> cone() {
    const float radius = 0.5F;
    const float half = 0.5F;
    const std::vector<glm::vec3> base = ring(radius, -half);
    const glm::vec3 apex(0.0F, half, 0.0F);

    // the side unrolls into a disc about the apex. The angle runs the other way round the disc from
    // round the cone, so each triangle keeps its winding seen from outside
    const glm::vec2 centre(0.25F, 0.75F);
    const float reach = 0.25F;
    const float delta = glm::two_pi<float>() / static_cast<float>(sides);
    const auto rim = [&](unsigned int index) {
        const float angle = -delta * static_cast<float>(index);
        return centre + reach * glm::vec2(std::cos(angle), std::sin(angle));
    };
    std::vector<std::vector<glm::vec3>> faces;
    std::vector<std::vector<glm::vec2>> uvs;
    faces.reserve(sides);
    uvs.reserve(sides);
    for (unsigned int index = 0; index < sides; index++) {
        faces.push_back({ base[index], base[(index + 1) % sides], apex });
        uvs.push_back({ rim(index), rim(index + 1), centre });
    }
    return built(faces, uvs);
}

/**
 **/
boost::shared_ptr<BRep> cylinder() {
    const float radius = 0.5F;
    const float half = 0.5F;
    const std::vector<glm::vec3> bottom = ring(radius, -half);
    const std::vector<glm::vec3> top = ring(radius, half);

    // the side unrolls into a strip across the top half. u falls as the angle rises, which
    // keeps each face's winding seen from outside, and the seam is where the angle is zero
    const auto along = [](unsigned int index) { return 1.0F - (static_cast<float>(index) / static_cast<float>(sides)); };
    std::vector<std::vector<glm::vec3>> faces;
    std::vector<std::vector<glm::vec2>> uvs;
    faces.reserve(sides);
    uvs.reserve(sides);
    for (unsigned int index = 0; index < sides; index++) {
        const unsigned int next = (index + 1) % sides;
        faces.push_back({ bottom[index], bottom[next], top[next], top[index] });
        uvs.push_back({ glm::vec2(along(index), 0.5F), glm::vec2(along(index + 1), 0.5F), glm::vec2(along(index + 1), 1.0F),
            glm::vec2(along(index), 1.0F) });
    }
    return built(faces, uvs);
}

};  // namespace v3d::brep
