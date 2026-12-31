/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "Layer.h"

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

};  // namespace

/**
 **/
Import figureOf(const std::vector<Layer>& layers, const std::vector<std::string>& images, const image::File& file, const std::string& name) {
    const boost::shared_ptr<flat::Figure> figure = boost::make_shared<flat::Figure>();
    figure->name(name);
    const boost::shared_ptr<flat::Joint> joint = boost::make_shared<flat::Joint>();
    joint->name("root");
    Import made{ .items = { figure, joint }, .parents = { std::nullopt, FIGURE }, .curves = { {}, {} } };

    flat::Setup setup;
    std::int64_t next = 1;
    flat::Skin skin{ .id = next++, .name = "default" };
    image::File painted = file;
    std::unordered_set<std::string> names;
    for (std::size_t index = 0; index < layers.size(); index++) {
        const Layer& layer = layers[index];
        const std::string called = Scene::unused(layer.name.empty() ? "Layer" : layer.name, names);
        names.insert(called);
        const std::int64_t part = static_cast<std::int64_t>(index) + 1;
        painted.parts.push_back({ .id = part, .name = called,
            .layer = image::Layer{ .id = layer.id, .name = layer.name, .frame = layer.frame, .image = images[index] } });

        const glm::vec2 size(layer.frame.size);
        const glm::vec2 middle = glm::vec2(layer.frame.corner) + ((size - glm::vec2(file.size)) / 2.0F);
        const std::int64_t slot = next++;
        const std::int64_t region = next++;
        setup.slots.push_back({ .id = slot, .name = called, .joint = static_cast<std::int64_t>(ROOT) + 1, .shows = layer.visible ? called : std::string(),
            .blend = layer.blend });
        setup.attachments.push_back({ .id = region, .name = called, .slot = slot,
            // a painting's y runs down, and a figure's up
            .shape = flat::Region{ .translation = glm::vec2(middle.x, -middle.y) / file.pixelsPerUnit, .size = size / file.pixelsPerUnit,
                .colour = glm::vec4(1.0F, 1.0F, 1.0F, layer.opacity), .images = { part } } });
        skin.attachments.push_back(region);
    }
    setup.skins.push_back(skin);
    made.figures.push_back({ .item = FIGURE, .joints = { { .item = ROOT, .name = "root" } }, .setup = setup });
    made.pictures.push_back({ .file = painted });
    return made;
}

};  // namespace v3d::editor::scene::exchange::painted
