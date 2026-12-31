/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cover.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>

#include <cmath>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::painted::again {

namespace {

namespace flat = item::flat;

glm::mat3 matrixOf(const flat::Region& region) {
    const float turn = glm::radians(region.rotation);
    const glm::vec2 size = region.size * region.scale;
    const glm::vec2 x = glm::vec2(std::cos(turn), std::sin(turn)) * size.x;
    const glm::vec2 y = glm::vec2(-std::sin(turn), std::cos(turn)) * size.y;
    return { glm::vec3(x, 0.0F), glm::vec3(y, 0.0F), glm::vec3(region.translation - ((x + y) * 0.5F), 1.0F) };
}

/**
 * The matrix that takes each UV of a mesh to its point with the least squares of what is left over.
 **/
std::optional<glm::mat3> matrixOf(const flat::Mesh& mesh) {
    const v3d::brep::BRep& geometry = *mesh.geometry;
    const std::vector<glm::vec2>& uvs = *geometry.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    std::vector<std::pair<glm::dvec2, glm::dvec2>> corners;
    glm::dvec2 middle(0.0);
    glm::dvec2 centre(0.0);
    for (v3d::brep::Index face = 0; face < geometry.faceCount(); face++) {
        for (const v3d::brep::Index corner : v3d::brep::faceLoop(geometry, face)) {
            corners.emplace_back(uvs[corner], glm::dvec2(geometry.vertex(geometry.edge(corner)->vertex())->point()));
            middle += corners.back().first;
            centre += corners.back().second;
        }
    }
    middle /= static_cast<double>(corners.size());
    centre /= static_cast<double>(corners.size());
    glm::dmat2 spread(0.0);
    glm::dmat2 across(0.0);
    for (const auto& [uv, point] : corners) {
        spread += glm::outerProduct(uv - middle, uv - middle);
        across += glm::outerProduct(point - centre, uv - middle);
    }
    // UVs in one line, or in one place, cover no area
    constexpr double LEAST = 1e-12;
    if (glm::determinant(spread) <= LEAST * spread[0][0] * spread[1][1]) {
        return std::nullopt;
    }
    const glm::dmat2 turn = across * glm::inverse(spread);
    const glm::dvec2 corner = centre - (turn * middle);
    return glm::mat3(glm::vec3(glm::vec2(turn[0]), 0.0F), glm::vec3(glm::vec2(turn[1]), 0.0F), glm::vec3(glm::vec2(corner), 1.0F));
}

};  // namespace

/**
 **/
std::optional<glm::mat3> coverOf(const flat::Attachment& attachment) {
    std::optional<glm::mat3> cover;
    if (const auto* const region = std::get_if<flat::Region>(&attachment.shape)) {
        cover = matrixOf(*region);
    } else if (const auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape)) {
        cover = matrixOf(*mesh);
    }
    return cover && std::isnormal(glm::determinant(*cover)) ? cover : std::nullopt;
}

/**
 **/
void moveBy(const glm::mat3& by, flat::Attachment::Shape* shape) {
    if (auto* const region = std::get_if<flat::Region>(shape)) {
        const glm::vec2 x(by[0]);
        const float along = glm::length(x);
        const float area = (by[0].x * by[1].y) - (by[1].x * by[0].y);
        region->translation = glm::vec2(by * glm::vec3(region->translation, 1.0F));
        region->rotation = glm::degrees(std::atan2(x.y, x.x));
        region->size *= glm::vec2(along, std::abs(area) / along);
        region->scale.y = area < 0.0F ? -1.0F : 1.0F;
    } else if (auto* const mesh = std::get_if<flat::Mesh>(shape)) {
        for (v3d::brep::Index each = 0; each < mesh->geometry->vertexCount(); each++) {
            const glm::vec2 point(mesh->geometry->vertex(each)->point());
            mesh->geometry->vertex(each)->point(glm::vec3(glm::vec2(by * glm::vec3(point, 1.0F)), 0.0F));
        }
        mesh->geometry->touch();
    }
}

};  // namespace v3d::editor::scene::exchange::painted::again
