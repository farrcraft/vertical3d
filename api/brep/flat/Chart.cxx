/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Chart.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Surface.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::flat {

namespace {

/**
 * Twice the area two sides of a triangle span, below 0 when the second is clockwise of the first.
 **/
double span(const glm::dvec2& first, const glm::dvec2& second) {
    return (first.x * second.y) - (first.y * second.x);
}

};  // namespace

/**
 **/
Chart::Chart(const Sides& sides) :
    sides_(sides) {
}

/**
 **/
std::expected<Chart, v3d::type::Failure> Chart::of(const BRep& mesh) {
    const Layer* const layer = mesh.attributes().find(Attributes::UV);
    const std::vector<glm::vec2>* const values = mesh.attributes().values<glm::vec2>(Attributes::UV);
    if (values == nullptr || layer->domain != Domain::Corner) {
        return v3d::type::fail("the mesh has no UVs");
    }
    std::vector<Triangle> places;
    std::vector<Triangle> uvs;
    for (Index face = 0; face < mesh.faceCount(); ++face) {
        std::map<Index, glm::vec2> shown;
        for (const Index half : faceLoop(mesh, face)) {
            shown.emplace(mesh.edge(half)->vertex(), (*values)[half]);
        }
        for (const std::array<Index, 3>& corners : triangulateFace(mesh, face)) {
            Triangle& place = places.emplace_back();
            Triangle& uv = uvs.emplace_back();
            for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                place[corner] = glm::vec2(mesh.vertex(corners[corner])->point());
                uv[corner] = shown.at(corners[corner]);
            }
        }
    }
    return sideOf(places).and_then([&](const Side& placed) -> std::expected<Chart, v3d::type::Failure> {
        if (!open(placed)) {
            return v3d::type::fail("the mesh has no area");
        }
        return sideOf(uvs).transform([&placed](const Side& showing) { return Chart({ .places = placed, .uvs = showing }); });
    });
}

/**
 **/
std::expected<Chart::Side, v3d::type::Failure> Chart::sideOf(const std::vector<Triangle>& triangles) {
    build::Polygons polygons;
    std::vector<bool> open;
    for (const Triangle& triangle : triangles) {
        polygons.counts.push_back(static_cast<std::uint32_t>(triangle.size()));
        for (const glm::vec2& point : triangle) {
            polygons.indices.push_back(static_cast<std::uint32_t>(polygons.points.size()));
            polygons.points.emplace_back(point, 0.0F);
        }
        const glm::dvec2 origin(triangle[0]);
        open.push_back(span(glm::dvec2(triangle[1]) - origin, glm::dvec2(triangle[2]) - origin) != 0.0);
    }
    build::Options options;
    options.weld = false;
    return build::mesh(polygons, options).transform([&](const build::Built& built) {
        return Side{ .triangles = triangles, .open = open, .surface = Surface(*built.mesh) };
    });
}

/**
 **/
bool Chart::open(const Side& side) {
    return std::ranges::find(side.open, true) != side.open.end();
}

/**
 **/
std::optional<glm::vec2> Chart::across(const Side& from, const Side& to, const glm::vec2& point) {
    const std::optional<Surface::Place> nearest = from.surface.nearest(glm::vec3(point, 0.0F), std::numeric_limits<float>::max(), from.open);
    if (!nearest) {
        return std::nullopt;
    }
    const Triangle& here = from.triangles[nearest->triangle];
    const Triangle& there = to.triangles[nearest->triangle];
    const glm::dvec2 origin(here[0]);
    const glm::dvec2 first = glm::dvec2(here[1]) - origin;
    const glm::dvec2 second = glm::dvec2(here[2]) - origin;
    const glm::dvec2 along = glm::dvec2(point) - origin;
    const double area = span(first, second);
    const double toFirst = span(along, second) / area;
    const double toSecond = span(first, along) / area;
    const glm::dvec2 start(there[0]);
    return glm::vec2(start + ((glm::dvec2(there[1]) - start) * toFirst) + ((glm::dvec2(there[2]) - start) * toSecond));
}

/**
 **/
glm::vec2 Chart::uvAt(const glm::vec2& place) const {
    // a chart always has a place with an area, so one is found
    return across(sides_.places, sides_.uvs, place).value_or(glm::vec2(0.0F));
}

/**
 **/
std::optional<glm::vec2> Chart::placeAt(const glm::vec2& uv) const {
    return across(sides_.uvs, sides_.places, uv);
}

};  // namespace v3d::brep::flat
