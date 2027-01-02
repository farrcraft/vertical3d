/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shaped.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "Layer.h"
#include "Traced.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::painted {

namespace flat = item::flat;

/**
 **/
flat::Attachment::Shape shapeOf(const Layer& layer, std::int64_t part, const image::File& file, std::vector<std::string>* notes) {
    // a painting's y runs down, and a figure's up
    const auto placed = [&file](const glm::vec2& pixel) {
        const glm::vec2 from = pixel - (glm::vec2(file.size) / 2.0F);
        return glm::vec2(from.x, -from.y) / file.pixelsPerUnit;
    };
    const glm::vec4 colour(1.0F, 1.0F, 1.0F, layer.opacity);
    const glm::vec2 corner(layer.frame.corner);
    const glm::vec2 size(layer.frame.size);
    if (layer.mesh) {
        bool speckled = false;
        const std::expected<flat::Mesh, v3d::type::Failure> mesh = traced(*layer.pixels, placed(corner), file.pixelsPerUnit, &speckled)
            .and_then([&](const boost::shared_ptr<v3d::brep::BRep>& geometry) -> std::expected<flat::Mesh, v3d::type::Failure> {
                flat::Mesh made{ .geometry = geometry, .colour = colour, .images = { part } };
                if (const auto checked = made.check(); !checked) {
                    return v3d::type::fail("the mesh " + checked.error().reason);
                }
                return made;
            });
        if (mesh) {
            if (speckled) {
                notes->push_back("the layer " + layer.name + " has specks of paint that its mesh leaves out");
            }
            return *mesh;
        }
        notes->push_back("the layer " + layer.name + " is a region and no mesh, since " + mesh.error().reason);
    }
    return flat::Region{ .translation = placed(corner + (size / 2.0F)), .size = size / file.pixelsPerUnit, .colour = colour, .images = { part } };
}

};  // namespace v3d::editor::scene::exchange::painted
