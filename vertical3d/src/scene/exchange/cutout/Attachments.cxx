/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Attachments.h"

#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/outline/Polygon.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Bound.h"
#include "Joints.h"
#include "Pictures.h"
#include "Points.h"
#include "Shapes.h"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

namespace rig = v3d::animation::rig;
namespace flat = item::flat;

/**
 * Why an attachment's own numbers cannot be used, or nothing when they can. The setup's check()
 * looks at them again, but names no attachment that could be left out.
 **/
std::expected<void, v3d::type::Failure> usable(const flat::Attachment::Shape& shape) {
    if (const auto* const region = std::get_if<flat::Region>(&shape)) {
        return region->valid() ? std::expected<void, v3d::type::Failure>() : v3d::type::fail("has no size, or a number that is not finite");
    }
    if (const auto* const mesh = std::get_if<flat::Mesh>(&shape)) {
        return mesh->check();
    }
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&shape)) {
        return linked->valid() ? std::expected<void, v3d::type::Failure>() : v3d::type::fail("has a colour that is not finite");
    }
    if (const auto* const clip = std::get_if<flat::outline::Clipping>(&shape)) {
        return flat::outline::checkPolygon(clip->geometry.get(), clip->binds);
    }
    if (const auto* const box = std::get_if<flat::outline::BoundingBox>(&shape)) {
        return flat::outline::checkPolygon(box->geometry.get(), box->binds);
    }
    if (const auto* const path = std::get_if<flat::outline::Path>(&shape)) {
        return path->check();
    }
    const flat::outline::Point& point = std::get<flat::outline::Point>(shape);
    const bool finite = std::isfinite(point.translation.x) && std::isfinite(point.translation.y) && std::isfinite(point.rotation);
    return finite ? std::expected<void, v3d::type::Failure>() : v3d::type::fail("has a number that is not finite");
}

};  // namespace

/**
 **/
Attachments::Attachments(const rig::Rig& rig, const Joints& joints, const std::vector<flat::Slot>& slots, Pictures* pictures, const std::string& where,
    std::vector<std::string>* notes) :
    rig_(rig), joints_(joints), slots_(slots), pictures_(pictures), where_(where), notes_(notes) {
    rig::world(rig, rig::rest(rig), &setup_);
}

/**
 **/
std::string Attachments::called(const Place& place) const {
    return where_ + ": " + place.name + " on the slot " + slots_[place.slot].name;
}

/**
 **/
Points Attachments::pointsOf(const rig::attachment::Vertices& vertices, const Place& place) const {
    return Points::of(vertices, rig_.slots[place.slot].joint, setup_);
}

/**
 **/
std::vector<flat::Attachment> Attachments::of(const std::vector<Place>& places) {
    std::vector<std::optional<flat::Attachment>> made(places.size());
    // a linked mesh can come before its source, whose stretch it needs
    for (const bool linked : { false, true }) {
        for (std::size_t each = 0; each < places.size(); each++) {
            const Place& place = places[each];
            const rig::Attachment& read = rig_.attachments[place.attachment];
            if (std::holds_alternative<rig::attachment::LinkedMesh>(read) != linked) {
                continue;
            }
            Shaped shape = std::visit([this, &place](const auto& kind) { return this->shapeOf(kind, place); }, read);
            if (shape) {
                if (const auto used = usable(*shape); !used) {
                    shape = std::unexpected(used.error());
                }
            }
            if (!shape) {
                notes_->push_back(called(place) + " is left out, because it " + shape.error().reason);
                sources_.erase(place.attachment);
                continue;
            }
            made[each] = flat::Attachment{ .id = place.id, .name = place.name, .slot = slots_[place.slot].id, .shape = std::move(*shape) };
        }
    }
    std::vector<flat::Attachment> kept;
    for (std::optional<flat::Attachment>& each : made) {
        if (each) {
            kept.push_back(std::move(*each));
        }
    }
    return kept;
}

/**
 **/
std::expected<Attachments::Shown, v3d::type::Failure> Attachments::shown(const rig::attachment::Images& images, const std::string& name,
    const Pictures::Stretch& stretch) {
    Shown made{ .shown = images.setup };
    for (std::size_t each = 0; each < images.images.size(); each++) {
        const std::string numbered = images.images.size() > 1 ? name + " " + std::to_string(each + 1) : name;
        const std::optional<std::int64_t> part = pictures_->nearest(Pictures::drawn(rig_.images[images.images[each]], stretch), numbered);
        if (!part) {
            return v3d::type::fail("shows an image that is in no file");
        }
        made.images.push_back(*part);
    }
    if (made.shown >= made.images.size()) {
        return v3d::type::fail("shows no image");
    }
    return made;
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::Region& region, const Place& place) {
    const std::expected<Shown, v3d::type::Failure> found = shown(region.images, place.name, {});
    if (!found) {
        return std::unexpected(found.error());
    }
    // a size below zero mirrors the region, as a scale does
    const glm::vec2 mirrored(region.size.x < 0.0F ? -1.0F : 1.0F, region.size.y < 0.0F ? -1.0F : 1.0F);
    flat::Region made{ .translation = region.translation, .rotation = glm::degrees(region.rotation), .scale = region.scale * mirrored,
        .size = region.size * mirrored, .colour = region.colour, .images = found->images, .shown = found->shown };
    if (made.valid()) {
        pictures_->show(made.images[made.shown], made.size);
    }
    return made;
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::Mesh& mesh, const Place& place) {
    if (mesh.images.setup >= mesh.images.images.size()) {
        return v3d::type::fail("shows no image");
    }
    Pictures::Stretch stretch;
    const std::optional<std::int64_t> part = pictures_->around(rig_.images[mesh.images.images[mesh.images.setup]], place.name, &stretch);
    if (!part) {
        return v3d::type::fail("shows an image that is in no file");
    }
    std::expected<Shown, v3d::type::Failure> found = shown(mesh.images, place.name, stretch);
    if (!found) {
        return std::unexpected(found.error());
    }
    found->images[found->shown] = *part;
    bool split = false;
    return meshOf(mesh, pointsOf(mesh.vertices, place), joints_, stretch, &split).transform([&](const Bound& bound) -> flat::Attachment::Shape {
        if (split) {
            notes_->push_back(called(place) + " has more than two triangles on an edge, so one of them has points of its own there");
        }
        sources_[place.attachment] = { .id = place.id, .stretch = stretch };
        return flat::Mesh{ .geometry = bound.geometry, .binds = bound.binds, .colour = mesh.colour, .images = found->images, .shown = found->shown };
    });
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::LinkedMesh& linked, const Place& place) {
    const auto source = sources_.find(linked.source);
    if (source == sources_.end()) {
        return v3d::type::fail("is linked to a mesh that is left out");
    }
    if (!linked.sourceDeform) {
        notes_->push_back(called(place) + " bends by keys of its own in the file, and by those of the mesh it is linked to here");
    }
    return shown(linked.images, place.name, source->second.stretch).transform([&](const Shown& found) -> flat::Attachment::Shape {
        return flat::LinkedMesh{ .source = source->second.id, .colour = linked.colour, .images = found.images, .shown = found.shown };
    });
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::Clipping& clip, const Place& place) {
    // a clip that ends at its own slot clips to the front, as one with no end does
    const bool ends = clip.end >= 0 && static_cast<std::size_t>(clip.end) < slots_.size() && static_cast<std::size_t>(clip.end) != place.slot;
    return polygonOf(pointsOf(clip.vertices, place), joints_).transform([&](const Bound& bound) -> flat::Attachment::Shape {
        return flat::outline::Clipping{ .geometry = bound.geometry, .binds = bound.binds, .end = ends ? slots_[static_cast<std::size_t>(clip.end)].id : 0,
            .outside = clip.outside };
    });
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::BoundingBox& box, const Place& place) {
    return polygonOf(pointsOf(box.vertices, place), joints_).transform([](const Bound& bound) -> flat::Attachment::Shape {
        return flat::outline::BoundingBox{ .geometry = bound.geometry, .binds = bound.binds };
    });
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::Point& point, const Place& /*place*/) {
    return flat::outline::Point{ .translation = point.translation, .rotation = glm::degrees(point.rotation) };
}

/**
 **/
Attachments::Shaped Attachments::shapeOf(const rig::attachment::Path& path, const Place& place) {
    return pathOf(path, pointsOf(path.vertices, place), joints_);
}

};  // namespace v3d::editor::scene::exchange::cutout
