/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Outlines.h"

#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <variant>
#include <vector>

#include "Change.h"
#include "outline/Drawing.h"
#include "outline/Ending.h"
#include "outline/Following.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
namespace shape = scene::item::flat::outline;
using Checked = std::expected<void, v3d::type::Failure>;

/**
 * Whether there are at least so many points, all finite.
 **/
Checked checkPoints(const outline::Drawing& drawing, std::size_t least, const std::string& what) {
    if (drawing.points.size() < least) {
        return v3d::type::fail(what + " has at least " + std::to_string(least) + " points");
    }
    const auto finite = [](const glm::vec2& point) { return std::isfinite(point.x) && std::isfinite(point.y); };
    if (!std::ranges::all_of(drawing.points, finite) || !std::ranges::all_of(drawing.handles, finite)) {
        return v3d::type::fail("a point is two finite numbers");
    }
    return {};
}

/**
 * One face of some points. Each is the vertex of the same number, and the face runs through them in
 * their order.
 **/
std::expected<boost::shared_ptr<brep::BRep>, v3d::type::Failure> polygon(const outline::Drawing& drawing) {
    if (const Checked checked = checkPoints(drawing, 3, "a polygon"); !checked) {
        return std::unexpected(checked.error());
    }
    if (!drawing.handles.empty()) {
        return v3d::type::fail("only a path has handles");
    }
    brep::build::Polygons polygons;
    for (const glm::vec2& point : drawing.points) {
        polygons.indices.push_back(static_cast<std::uint32_t>(polygons.points.size()));
        polygons.points.emplace_back(point, 0.0F);
    }
    polygons.counts.push_back(static_cast<std::uint32_t>(drawing.points.size()));
    // this winding is the one that leaves the order as it is
    return brep::build::mesh(polygons, { .winding = brep::build::Winding::Clockwise, .weld = false })
        .transform([](const brep::build::Built& built) { return built.mesh; });
}

/**
 * A curve through some points, whose handles are placed from them where none are given.
 **/
std::expected<v3d::curve::Curve, v3d::type::Failure> curve(const outline::Drawing& drawing, bool closed) {
    if (const Checked checked = checkPoints(drawing, 2, "a path"); !checked) {
        return std::unexpected(checked.error());
    }
    if (!drawing.handles.empty() && drawing.handles.size() != drawing.points.size() * 2) {
        return v3d::type::fail("each point has two handles, and there are " + std::to_string(drawing.points.size()) + " points and " +
            std::to_string(drawing.handles.size()) + " handles");
    }
    v3d::curve::Bezier bezier;
    for (std::size_t each = 0; each < drawing.points.size(); each++) {
        v3d::curve::BezierPoint& point = bezier.points.emplace_back(v3d::curve::BezierPoint{ .position = glm::vec3(drawing.points[each], 0.0F) });
        if (!drawing.handles.empty()) {
            point.left = glm::vec3(drawing.handles[each * 2], 0.0F);
            point.right = glm::vec3(drawing.handles[(each * 2) + 1], 0.0F);
            point.leftType = v3d::curve::Handle::Free;
            point.rightType = v3d::curve::Handle::Free;
        }
    }
    v3d::curve::settle(&bezier, closed);
    return v3d::curve::Curve{ .shape = bezier, .closed = closed };
}

/**
 * Set what is given of a clip on a slot.
 **/
Checked end(const flat::Setup& setup, const outline::Ending& ending, std::int64_t own, shape::Clipping* clip) {
    clip->outside = ending.outside.value_or(clip->outside);
    if (!ending.slot) {
        return {};
    }
    const auto slot = std::ranges::find(setup.slots, *ending.slot, &flat::Slot::name);
    if (!ending.slot->empty() && (slot == setup.slots.end() || slot->id == own)) {
        return v3d::type::fail(slot == setup.slots.end() ? "there is no slot called " + *ending.slot : "a clip ends at another slot than its own");
    }
    clip->end = ending.slot->empty() ? 0 : slot->id;
    return {};
}

/**
 * Add something to a slot, which shows it when it shows nothing.
 **/
void put(Change::Draft* draft, flat::Slot* slot, const std::string& name, const flat::Attachment::Shape& shape) {
    const std::string kind(flat::Attachment{ .shape = shape }.kind());
    const std::string added = draft->add(slot->id, name.empty() ? kind : name, shape);
    if (slot->shows.empty()) {
        slot->shows = added;
    }
    draft->said = "added the " + kind + " " + added + " to the slot " + slot->name;
}

/**
 * The failure of a change that an attachment is of the wrong kind for.
 **/
std::unexpected<v3d::type::Failure> wrongKind(const flat::Attachment& attachment, const std::string& wanted) {
    return v3d::type::fail(attachment.name + " is a " + std::string(attachment.kind()) + ", and not " + wanted);
}

};  // namespace

/**
 **/
Change::Made addClip(const Change::Subject& subject, const outline::Drawing& drawing, const outline::Ending& ending, const std::string& name) {
    return Change::ofSlot(subject, {}, "add clip", [&](Change::Draft* draft, flat::Slot* slot) {
        return polygon(drawing).and_then([&](const boost::shared_ptr<brep::BRep>& geometry) {
            shape::Clipping clip{ .geometry = geometry };
            return end(draft->setup, ending, slot->id, &clip).transform([&]() { put(draft, slot, name, clip); });
        });
    });
}

/**
 **/
Change::Made addBox(const Change::Subject& subject, const outline::Drawing& drawing, const std::string& name) {
    return Change::ofSlot(subject, {}, "add bounding box", [&](Change::Draft* draft, flat::Slot* slot) {
        return polygon(drawing).transform([&](const boost::shared_ptr<brep::BRep>& geometry) {
            put(draft, slot, name, shape::BoundingBox{ .geometry = geometry });
        });
    });
}

/**
 **/
Change::Made addPoint(const Change::Subject& subject, const glm::vec2& translation, float rotation, const std::string& name) {
    return Change::ofSlot(subject, {}, "add point", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        put(draft, slot, name, shape::Point{ .translation = translation, .rotation = rotation });
        return {};
    });
}

/**
 **/
Change::Made addPath(const Change::Subject& subject, const outline::Drawing& drawing, const outline::Following& following, const std::string& name) {
    return Change::ofSlot(subject, {}, "add path", [&](Change::Draft* draft, flat::Slot* slot) {
        return curve(drawing, following.closed.value_or(false)).transform([&](const v3d::curve::Curve& drawn) {
            put(draft, slot, name, shape::Path{ .curve = drawn, .constantSpeed = following.constantSpeed.value_or(true) });
        });
    });
}

/**
 **/
Change::Made drawRegion(const Change::Subject& subject, const outline::Drawing& drawing) {
    return Change::ofRegion(subject, {}, "draw region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        auto* const path = std::get_if<shape::Path>(&attachment->shape);
        const bool polygonal = std::holds_alternative<shape::Clipping>(attachment->shape) || std::holds_alternative<shape::BoundingBox>(attachment->shape);
        if (path == nullptr && !polygonal) {
            return wrongKind(*attachment, "a clip, a bounding box or a path, whose points can be drawn");
        }
        const bool same = shape::pointCount(*attachment) == drawing.points.size();
        const bool parted = !same && !attachment->joints().empty();
        draft->said = "drew the " + std::string(attachment->kind()) + " " + subject.region + " through " + std::to_string(drawing.points.size()) + " points" +
            (parted ? ", and unbound it, since it had another number of them" : "");
        if (!same) {
            attachment->unbind(attachment->joints());
        }
        if (path != nullptr) {
            if (!same) {
                path->influences.clear();
            }
            return curve(drawing, path->curve.closed).transform([path](const v3d::curve::Curve& drawn) { path->curve = drawn; });
        }
        return polygon(drawing).transform([&](const boost::shared_ptr<brep::BRep>& geometry) {
            if (same) {
                shape::moveAll(attachment, [&drawing](std::size_t control, const glm::vec2& /*point*/) { return drawing.points[control]; });
            } else {
                attachment->geometry(geometry);
            }
        });
    });
}

/**
 **/
Change::Made endClip(const Change::Subject& subject, const outline::Ending& ending) {
    return Change::ofRegion(subject, {}, "end clip", [&](Change::Draft* draft, const flat::Slot* slot, flat::Attachment* attachment) -> Checked {
        auto* const clip = std::get_if<shape::Clipping>(&attachment->shape);
        if (clip == nullptr) {
            return wrongKind(*attachment, "a clip");
        }
        return end(draft->setup, ending, slot->id, clip).transform([&]() {
            const flat::Slot* const last = draft->setup.slot(clip->end);
            draft->said = "made the clip " + subject.region + " show the parts " + (clip->outside ? "outside" : "inside") + " it, to " +
                (last == nullptr ? std::string("the front") : "the slot " + last->name);
        });
    });
}

/**
 **/
Change::Made changePath(const Change::Subject& subject, const outline::Following& following) {
    return Change::ofRegion(subject, {}, "change path", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        auto* const path = std::get_if<shape::Path>(&attachment->shape);
        if (path == nullptr) {
            return wrongKind(*attachment, "a path");
        }
        path->constantSpeed = following.constantSpeed.value_or(path->constantSpeed);
        path->curve.closed = following.closed.value_or(path->curve.closed);
        // the handles at its ends are placed otherwise once they join
        v3d::curve::settle(&std::get<v3d::curve::Bezier>(path->curve.shape), path->curve.closed);
        draft->said = "changed the path " + subject.region;
        return {};
    });
}

};  // namespace v3d::editor::command::figure
