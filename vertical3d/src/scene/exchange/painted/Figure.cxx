/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "Arrangement.h"
#include "Layer.h"
#include "Traced.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::painted {

namespace {

namespace flat = item::flat;

/** The places of the items in the import. An import names a joint by its place plus one. **/
constexpr std::size_t FIGURE = 0;
constexpr std::size_t ROOT = 1;

/**
 * The id in the import of the part a layer is.
 **/
std::int64_t partOf(std::size_t layer) {
    return static_cast<std::int64_t>(layer) + 1;
}

/**
 * What shows a layer: a mesh when it is tagged as one and can be traced, and a region otherwise.
 *
 * @param part the id of the layer's part
 * @param file the painted file, with the canvas's size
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

};  // namespace

/**
 **/
Import figureOf(const std::vector<Layer>& layers, const std::vector<std::string>& images, const image::File& file, const std::string& name) {
    const boost::shared_ptr<flat::Figure> figure = boost::make_shared<flat::Figure>();
    figure->name(name);
    const boost::shared_ptr<flat::Joint> joint = boost::make_shared<flat::Joint>();
    joint->name("root");
    Import made{ .items = { figure, joint }, .parents = { std::nullopt, FIGURE }, .curves = { {}, {} } };

    const Arrangement arranged = Arrangement::of(layers);
    made.notes = arranged.notes;
    image::File painted = file;
    std::unordered_set<std::string> names;
    for (std::size_t index = 0; index < layers.size(); index++) {
        const Layer& layer = layers[index];
        const std::string called = Scene::unused(layer.called, names);
        names.insert(called);
        painted.parts.push_back({ .id = partOf(index), .name = called,
            .layer = image::Layer{ .id = layer.id, .name = layer.name, .frame = layer.frame, .image = images[index] } });
    }

    flat::Setup setup;
    std::int64_t next = 1;
    for (const std::string& skin : arranged.skins) {
        setup.skins.push_back({ .id = next++, .name = skin });
    }
    setup.worn = arranged.worn == 0 ? 0 : setup.skins[arranged.worn].id;
    for (const Arrangement::Slot& slot : arranged.slots) {
        const std::int64_t id = next++;
        setup.slots.push_back({ .id = id, .name = slot.name, .joint = static_cast<std::int64_t>(ROOT) + 1, .shows = slot.shows, .blend = slot.blend });
        for (const std::size_t index : slot.layers) {
            const Arrangement::Placed& placed = arranged.layers[index];
            const std::int64_t attachment = next++;
            setup.attachments.push_back({ .id = attachment, .name = placed.name, .slot = id,
                .shape = shapeOf(layers[index], partOf(index), file, &made.notes) });
            setup.skins[placed.skin].attachments.push_back(attachment);
        }
    }
    made.figures.push_back({ .item = FIGURE, .joints = { { .item = ROOT, .name = "root" } }, .setup = setup });
    made.pictures.push_back({ .file = painted });
    return made;
}

};  // namespace v3d::editor::scene::exchange::painted
