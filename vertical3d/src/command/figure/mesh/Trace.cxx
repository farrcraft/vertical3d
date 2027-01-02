/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Trace.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Recut.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/figure/mesh/Retrace.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <expected>
#include <string>
#include <variant>

#include "Built.h"
#include "Outlining.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;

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
        const std::expected<scene::figure::mesh::Retraced, v3d::type::Failure> made = scene::figure::mesh::retrace(geometry.get(), **image, outlining.outline, outlining.spacing);
        if (!made) {
            return std::unexpected(made.error());
        }
        const std::string points = document::counted(geometry->vertexCount(), "point", "points");
        if (const auto* const region = std::get_if<flat::Region>(&attachment->shape)) {
            attachment->shape = flat::Mesh{ .geometry = geometry, .colour = region->colour, .images = region->images, .shown = region->shown };
            draft->said = "traced the region " + subject.region + " as a mesh of " + points;
        } else {
            attachment->geometry(geometry);
            draft->said = "traced the mesh " + subject.region + " again, with " + points + kept(*geometry, made->recut);
        }
        draft->said += made->speckled ? ". Left out specks of paint under " + document::counted(outlining.outline.speck, "pixel", "pixels") : "";
        draft->chosen = Change::Draft::Chosen{ .attachment = attachment->id };
        return {};
    });
}

};  // namespace v3d::editor::command::figure::mesh
