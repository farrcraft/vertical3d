/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Traced.h"

#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/Outline.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/brep/Index.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/outline/Polygon.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/WireframeVisitor.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "Posed.h"

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

namespace {

namespace rig = v3d::animation::rig;
namespace outline = scene::item::flat::outline;
using scene::item::Component;

/**
 * How long a point's arrow is, in the units of its figure, and how large its cross and the barbs of
 * the arrow are against that.
 **/
constexpr float ARROW = 0.25F;
constexpr float CROSS = 0.3F;

/**
 * How large a box at a point is, against the larger side of what the point is of.
 **/
constexpr float MARKER = 0.015F;

/**
 * Whether the points of what a slot shows can be picked, and it is drawn as selected.
 **/
bool open(const Posed& posed, const Traced& each) {
    const boost::shared_ptr<scene::item::Item> joint = posed.jointOf(each.slot);
    return posed.figure->selected() || (joint && joint->selected());
}

const scene::item::flat::Attachment& attachmentOf(const Posed& posed, const Traced& each) {
    return posed.figure->setup().attachments[each.attachment];
}

/**
 * The points of an outline, each with its number among the figure's.
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> pointsOf(const Posed& posed, const Traced& each) {
    const scene::item::flat::Attachment& attachment = attachmentOf(posed, each);
    const v3d::brep::Index first = outline::firstPoint(posed.figure->setup(), each.attachment);
    std::vector<std::pair<v3d::brep::Index, glm::vec3>> points;
    if (std::holds_alternative<outline::Path>(attachment.shape)) {
        for (std::size_t control = 1; control < each.at.positions.size(); control += outline::Path::CONTROLS) {
            points.emplace_back(first + static_cast<v3d::brep::Index>(control / outline::Path::CONTROLS), glm::vec3(each.at.positions[control], 0.0F));
        }
        return points;
    }
    const std::vector<v3d::brep::Index> order = attachment.geometry() ? outline::loopOf(*attachment.geometry()) : std::vector<v3d::brep::Index>{ 0 };
    for (std::size_t place = 0; place < order.size() && place < each.at.positions.size(); place++) {
        points.emplace_back(first + order[place], glm::vec3(each.at.positions[place], 0.0F));
    }
    return points;
}

/**
 * The handles of a path's outline, each with its number, the left and the right of each point in
 * turn.
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> handlesOf(const Posed& posed, const Traced& each) {
    std::vector<std::pair<v3d::brep::Index, glm::vec3>> handles;
    if (!std::holds_alternative<outline::Path>(attachmentOf(posed, each).shape)) {
        return handles;
    }
    v3d::brep::Index part = outline::firstPoint(posed.figure->setup(), each.attachment) * 2;
    for (std::size_t control = 0; control + 2 < each.at.positions.size(); control += outline::Path::CONTROLS) {
        handles.emplace_back(part++, glm::vec3(each.at.positions[control], 0.0F));
        handles.emplace_back(part++, glm::vec3(each.at.positions[control + 2], 0.0F));
    }
    return handles;
}

/**
 * The curve of a path where it stands, as points to draw lines through.
 **/
std::vector<glm::vec3> curveOf(const Traced& each, bool closed) {
    v3d::curve::Bezier bezier;
    for (std::size_t control = 0; control + 2 < each.at.positions.size(); control += outline::Path::CONTROLS) {
        bezier.points.push_back({ .position = glm::vec3(each.at.positions[control + 1], 0.0F), .left = glm::vec3(each.at.positions[control], 0.0F),
            .right = glm::vec3(each.at.positions[control + 2], 0.0F), .leftType = v3d::curve::Handle::Free, .rightType = v3d::curve::Handle::Free });
    }
    return v3d::curve::evaluate({ .shape = bezier, .closed = closed }, v3d::curve::Curves::DEFAULT_RESOLUTION);
}

/**
 * Draw a point as a cross, with an arrow the way it points.
 **/
void arrow(const rig::Outline& at, const glm::vec4& colour, v3d::render::realtime::canvas::Line* canvas) {
    const glm::vec2 along = glm::vec2(std::cos(at.rotation), std::sin(at.rotation)) * ARROW;
    const glm::vec2 across(-along.y, along.x);
    const auto line = [&at, &colour, canvas](const glm::vec2& from, const glm::vec2& to) {
        canvas->line(glm::vec3(at.positions.front() + from, 0.0F), glm::vec3(at.positions.front() + to, 0.0F), colour);
    };
    line(along * -CROSS, along);
    line(across * -CROSS, across * CROSS);
    line(along, (along * (1.0F - CROSS)) + (across * CROSS));
    line(along, (along * (1.0F - CROSS)) - (across * CROSS));
}

/**
 * Draw the lines of an outline.
 **/
void draw(const Posed& posed, const Traced& each, const glm::vec4& colour, v3d::render::realtime::canvas::Line* canvas) {
    const scene::item::flat::Attachment& attachment = attachmentOf(posed, each);
    if (std::holds_alternative<outline::Point>(attachment.shape)) {
        arrow(each.at, colour, canvas);
        return;
    }
    if (const auto* const path = std::get_if<outline::Path>(&attachment.shape)) {
        const std::vector<glm::vec3> points = curveOf(each, path->curve.closed);
        for (std::size_t place = 0; place + 1 < points.size(); place++) {
            canvas->line(points[place], points[place + 1], colour);
        }
        return;
    }
    for (std::size_t place = 0; place < each.at.positions.size(); place++) {
        canvas->line(glm::vec3(each.at.positions[place], 0.0F), glm::vec3(each.at.positions[(place + 1) % each.at.positions.size()], 0.0F), colour);
    }
}

/**
 * Draw a box at each point of an outline, and a line to each handle where the view shows them.
 **/
void marks(const Posed& posed, const Traced& each, bool handles, const scene::item::Components& components, v3d::render::realtime::canvas::Line* canvas) {
    const unsigned int id = posed.figure->id();
    const auto colour = [&components, id](Component kind, v3d::brep::Index part) {
        return components.selected(id, kind, part) ? WireframeVisitor::selection : OUTLINE;
    };
    const std::vector<std::pair<v3d::brep::Index, glm::vec3>> points = pointsOf(posed, each);
    glm::vec3 low = points.front().second;
    glm::vec3 high = low;
    for (const auto& [part, point] : points) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    const float across = std::max(high.x - low.x, high.y - low.y);
    const glm::vec3 corner((across > 0.0F ? across : 1.0F) * MARKER);
    for (const auto& [part, point] : points) {
        canvas->box(point - corner, point + corner, colour(Component::Vertex, part));
    }
    if (!handles) {
        return;
    }
    const std::vector<std::pair<v3d::brep::Index, glm::vec3>> ends = handlesOf(posed, each);
    for (std::size_t place = 0; place < ends.size(); place++) {
        const auto& [part, handle] = ends[place];
        canvas->line(points[place / 2].second, handle, colour(Component::Handle, part));
        canvas->box(handle - corner, handle + corner, colour(Component::Handle, part));
    }
}

};  // namespace

/**
 **/
std::vector<Traced> traced(const rig::Rig& rig, const rig::Pose& pose, std::size_t skin) {
    // the engine gives no outline for a clip, and one for a box of the same points
    std::optional<rig::Rig> boxed;
    for (std::size_t place = 0; place < rig.attachments.size(); place++) {
        if (const auto* const clip = std::get_if<rig::attachment::Clipping>(&rig.attachments[place])) {
            if (!boxed) {
                boxed = rig;
            }
            boxed->attachments[place] = rig::attachment::BoundingBox{ .vertices = clip->vertices };
        }
    }
    const rig::Rig& read = boxed ? *boxed : rig;
    std::vector<Traced> found;
    for (std::size_t slot = 0; slot < rig.slots.size(); slot++) {
        const std::optional<rig::Outline> at = rig::outline(read, pose, skin, static_cast<std::uint16_t>(slot));
        if (at) {
            const std::pair name{ static_cast<std::uint16_t>(slot), static_cast<std::uint16_t>(pose.slots[slot].attachment) };
            // the engine gives what the default skin has where the one worn has nothing of the name
            const auto own = rig.skins[skin].attachments.find(name);
            const auto shown = own != rig.skins[skin].attachments.end() ? own : rig.skins.front().attachments.find(name);
            found.push_back({ .attachment = shown->second, .slot = slot, .at = *at });
        }
    }
    return found;
}

/**
 **/
std::vector<std::pair<v3d::brep::Index, glm::vec3>> partsOf(const Posed& posed, Component kind) {
    std::vector<std::pair<v3d::brep::Index, glm::vec3>> parts;
    for (const Traced& each : posed.traced) {
        if (open(posed, each) && (kind == Component::Vertex || kind == Component::Handle)) {
            const std::vector<std::pair<v3d::brep::Index, glm::vec3>> own = kind == Component::Vertex ? pointsOf(posed, each) : handlesOf(posed, each);
            parts.insert(parts.end(), own.begin(), own.end());
        }
    }
    return parts;
}

/**
 **/
void trace(const std::vector<Posed>& figures, const glm::mat4& toward, const ViewPort::Visible& visible, const scene::item::Components& components,
    v3d::render::realtime::canvas::Line* canvas) {
    if (!visible.outlines) {
        return;
    }
    for (const Posed& posed : figures) {
        canvas->push();
        canvas->transform(toward * posed.world);
        for (const Traced& each : posed.traced) {
            const bool selected = open(posed, each);
            draw(posed, each, selected ? WireframeVisitor::selection : OUTLINE, canvas);
            if (selected && visible.controls) {
                marks(posed, each, visible.handles, components, canvas);
            }
        }
        canvas->pop();
    }
}

};  // namespace v3d::editor::view::figure
