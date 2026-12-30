/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Source.h"

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::figure {

namespace {

/**
 * A part and where it lies on the image that shows it. A layer has an image of its own, all of it
 * the layer's.
 **/
Source::Image imageOf(const image::File& file, std::int64_t part) {
    Source::Image made{ .part = part, .path = file.path };
    const auto found = std::ranges::find(file.parts, part, &image::Part::id);
    if (found == file.parts.end()) {
        return made;
    }
    if (const std::optional<image::Layer>& layer = found->layer) {
        made.path = layer->image;
        return made;
    }
    if (const std::optional<image::Area>& area = found->area) {
        const glm::vec2 size(file.size);
        made.min = glm::vec2(area->corner) / size;
        made.max = glm::vec2(area->corner + area->size) / size;
    }
    return made;
}

};  // namespace

/**
 **/
Source Source::of(const Scene& scene, const item::flat::Figure& figure) {
    Source source{ .name = figure.name(), .lit = figure.lit(), .setup = figure.setup() };
    source.setup.worn = 0;
    const boost::shared_ptr<item::Item> held = scene.item(figure.id());
    for (const boost::shared_ptr<item::flat::Joint>& joint : held ? flatJoints(scene, held) : FlatJoints()) {
        const boost::shared_ptr<item::flat::Joint> above = item::as<item::flat::Joint>(scene.parent(joint->id()));
        source.joints.push_back({ .id = joint->documentId(), .parent = above ? above->documentId() : 0, .name = joint->rigName(),
            .rest = joint->pose().rest, .inherit = joint->pose().inherit, .length = joint->length() });
    }
    std::set<std::int64_t> seen;
    for (const item::flat::Attachment& attachment : source.setup.attachments) {
        if (const boost::shared_ptr<v3d::brep::BRep> geometry = attachment.geometry()) {
            source.shapes.push_back(geometry->changes());
        }
        for (const std::int64_t part : attachment.images()) {
            const boost::shared_ptr<const image::File> file = scene.imageOf(part);
            if (file && seen.insert(part).second) {
                source.images.push_back(imageOf(*file, part));
            }
        }
    }
    return source;
}

};  // namespace v3d::editor::scene::figure
