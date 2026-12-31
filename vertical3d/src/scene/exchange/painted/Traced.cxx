/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Traced.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/flat/Cut.h>
#include <api/brep/flat/Shape.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/image/Image.h>
#include <api/image/outline/Settings.h>
#include <api/image/outline/Trace.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted {

namespace {

namespace brep = v3d::brep;
namespace outline = v3d::image::outline;

/**
 * Build the triangles of a cut, whose points are in pixels with y down.
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> built(const brep::flat::Cut& cut, const glm::vec2& pixels, float pixelsPerUnit,
    const glm::vec2& corner) {
    brep::build::Polygons polygons;
    for (const glm::vec2& point : cut.points) {
        polygons.points.emplace_back(corner + (glm::vec2(point.x, -point.y) / pixelsPerUnit), 0.0F);
    }
    std::vector<glm::vec2> uvs;
    for (const auto& triangle : cut.triangles) {
        polygons.counts.push_back(3);
        for (const brep::Index point : triangle) {
            const glm::vec2 along = cut.points[point] / pixels;
            polygons.indices.push_back(point);
            uvs.emplace_back(along.x, 1.0F - along.y);
        }
    }
    polygons.corners.push_back({ .name = std::string(brep::Attributes::UV), .domain = brep::Domain::Corner, .type = brep::Type::Uv, .values = uvs });
    // a cut winds from x to y, which is clockwise once y runs up
    return brep::build::mesh(polygons, { .winding = brep::build::Winding::Clockwise, .weld = false }).transform([](const brep::build::Built& made) {
        return made.mesh;
    });
}

};  // namespace

/**
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> traced(const v3d::image::Image& image, const glm::vec2& corner, float pixelsPerUnit,
    bool* speckled) {
    const outline::Settings settings;
    const std::expected<std::vector<outline::Polygon>, v3d::type::Failure> outlines = outline::trace(image, settings);
    if (!outlines) {
        return std::unexpected(outlines.error());
    }
    outline::Settings every = settings;
    every.speck = 0;
    const std::expected<std::vector<outline::Polygon>, v3d::type::Failure> all = outline::trace(image, every);
    *speckled = all && *all != *outlines;
    if (outlines->empty()) {
        return v3d::type::fail(*speckled ? "it has no more than specks of paint" : "nothing is painted on it");
    }
    return brep::flat::cut(brep::flat::Shape::of(*outlines)).and_then([&](const brep::flat::Cut& cut) {
        return built(cut, glm::vec2(image.width(), image.height()), pixelsPerUnit, corner);
    });
}

};  // namespace v3d::editor::scene::exchange::painted
