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
#include <api/brep/Layer.h>
#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/figure/mesh/Retrace.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted {

namespace {

namespace brep = v3d::brep;

/**
 * The rectangle that shows a whole image, as two triangles.
 *
 * @param corner where the image's top left corner is, with y running up
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> rectangle(const glm::vec2& corner, const glm::vec2& size) {
    brep::build::Polygons polygons;
    const std::vector<glm::vec2> uvs{ { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F } };
    for (const glm::vec2& uv : uvs) {
        polygons.points.emplace_back(corner + (glm::vec2(uv.x, uv.y - 1.0F) * size), 0.0F);
    }
    polygons.counts = { 3, 3 };
    polygons.indices = { 0, 1, 2, 0, 2, 3 };
    std::vector<glm::vec2> corners;
    corners.reserve(polygons.indices.size());
    for (const std::uint32_t point : polygons.indices) {
        corners.push_back(uvs[point]);
    }
    polygons.corners.push_back({ .name = std::string(brep::Attributes::UV), .domain = brep::Domain::Corner, .type = brep::Type::Uv, .values = corners });
    return brep::build::mesh(polygons, { .winding = brep::build::Winding::CounterClockwise, .weld = false }).transform([](const brep::build::Built& made) {
        return made.mesh;
    });
}

};  // namespace

/**
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> traced(const v3d::image::Image& image, const glm::vec2& corner, float pixelsPerUnit,
    bool* speckled) {
    return rectangle(corner, glm::vec2(image.width(), image.height()) / pixelsPerUnit)
        .and_then([&](const boost::shared_ptr<brep::BRep>& mesh) {
            return figure::mesh::retrace(mesh.get(), image, {}).transform([&](const figure::mesh::Retraced& made) {
                *speckled = made.speckled;
                return mesh;
            });
        });
}

};  // namespace v3d::editor::scene::exchange::painted
