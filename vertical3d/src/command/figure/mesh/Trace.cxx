/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Trace.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Chart.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/flat/Recut.h>
#include <api/image/Image.h>
#include <api/image/outline/Settings.h>
#include <api/image/outline/Trace.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <expected>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Built.h"
#include "Outlining.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
namespace outline = v3d::image::outline;
using Checked = std::expected<void, v3d::type::Failure>;
using Outlines = std::vector<outline::Polygon>;

/**
 * The outlines of an image's paint, in pixels.
 * @param speckled receives whether an island was left out as a speck
 **/
std::expected<Outlines, v3d::type::Failure> outlinesOf(const v3d::image::Image& image, const outline::Settings& settings, bool* speckled) {
    std::expected<Outlines, v3d::type::Failure> outlines = outline::trace(image, settings);
    if (!outlines) {
        return outlines;
    }
    outline::Settings every = settings;
    every.speck = 0;
    const std::expected<Outlines, v3d::type::Failure> all = outline::trace(image, every);
    *speckled = all && *all != *outlines;
    if (outlines->empty()) {
        return v3d::type::fail(*speckled ? "its image has only specks of paint" : "nothing is painted on its image");
    }
    return outlines;
}

/**
 * Take outlines from the pixels of an image to where a mesh shows them.
 **/
std::expected<Outlines, v3d::type::Failure> placed(const Outlines& outlines, const v3d::image::Image& image, const brep::BRep& geometry) {
    const std::expected<brep::flat::Chart, v3d::type::Failure> chart = brep::flat::Chart::of(geometry);
    if (!chart) {
        return std::unexpected(chart.error());
    }
    const glm::vec2 size(image.width(), image.height());
    Outlines made = outlines;
    for (outline::Polygon& polygon : made) {
        for (glm::vec2& point : polygon) {
            const glm::vec2 along = point / size;
            const std::optional<glm::vec2> place = chart->placeAt(glm::vec2(along.x, 1.0F - along.y));
            if (!place) {
                return v3d::type::fail("its UVs cover no area of the image");
            }
            point = *place;
        }
    }
    return made;
}

/**
 * The geometry a trace starts from: a copy of a mesh's, or a region's rectangle.
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> startOf(const flat::Attachment& attachment) {
    if (const auto* const region = std::get_if<flat::Region>(&attachment.shape)) {
        return built(*region, {});
    }
    if (const auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape)) {
        return boost::make_shared<brep::BRep>(*mesh->geometry);
    }
    return v3d::type::fail(attachment.name + " is a " + std::string(attachment.kind()) + ", and only a region or a mesh of its own is traced");
}

/**
 * What a mesh traced again has kept of the old one, and what it has lost.
 **/
std::string kept(const brep::BRep& geometry, const brep::flat::Recut& made) {
    const bool weighed = geometry.attributes().find(brep::Attributes::WEIGHTS) != nullptr;
    const bool shaped = !scene::deform::targetsOf(geometry.attributes()).empty();
    std::string said;
    if (weighed || shaped) {
        said = std::string(". The ") + (weighed ? "weights" : "") + (weighed && shaped ? " and " : "") + (shaped ? "blend shapes" : "") +
            " are taken from the nearest places on the old mesh";
    }
    return said + (made.released == 0 ? "" : ". Lost " + document::counted(made.released, "fixed edge", "fixed edges"));
}

};  // namespace

/**
 **/
Change::Made trace(const Change::Subject& subject, const Pixels& pixels, const Outlining& outlining) {
    return Change::ofRegion(subject, {}, "trace", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const auto start = startOf(*attachment);
        if (!start) {
            return std::unexpected(start.error());
        }
        const boost::shared_ptr<brep::BRep>& geometry = *start;
        const auto image = pixels(attachment->images()[attachment->shown()]);
        if (!image) {
            return std::unexpected(image.error());
        }
        bool speckled = false;
        const auto made = outlinesOf(**image, outlining.outline, &speckled)
            .and_then([&](const Outlines& outlines) { return placed(outlines, **image, *geometry); })
            .and_then([&](const Outlines& outlines) { return brep::flat::replaceOutlines(*geometry, outlines, outlining.spacing); });
        if (!made) {
            return std::unexpected(made.error());
        }
        const std::string points = document::counted(geometry->vertexCount(), "point", "points");
        if (const auto* const region = std::get_if<flat::Region>(&attachment->shape)) {
            attachment->shape = flat::Mesh{ .geometry = geometry, .colour = region->colour, .images = region->images, .shown = region->shown };
            draft->said = "traced the region " + subject.region + " as a mesh of " + points;
        } else {
            attachment->geometry(geometry);
            draft->said = "traced the mesh " + subject.region + " again, with " + points + kept(*geometry, *made);
        }
        draft->said += speckled ? ". Left out specks of paint under " + document::counted(outlining.outline.speck, "pixel", "pixels") : "";
        draft->chosen = Change::Draft::Chosen{ .attachment = attachment->id };
        return {};
    });
}

};  // namespace v3d::editor::command::figure::mesh
