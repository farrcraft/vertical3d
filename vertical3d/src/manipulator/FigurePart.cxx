/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigurePart.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/curve/Curve.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Grip.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Spot.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::manipulator {

namespace {

namespace flat = scene::item::flat;
namespace outline = scene::item::flat::outline;

/**
 * Where each joint of a figure stands in its plane, by document id.
 **/
using Stands = std::map<std::int64_t, glm::mat3>;

/**
 * What a control follows: matrices, each with its share.
 **/
using Shares = std::vector<std::pair<glm::mat3, float>>;

/**
 * The matrices weighted by their shares, which need not sum to one.
 * @param alone what a control with no shares follows
 **/
glm::mat3 blended(const Shares& shares, const glm::mat3& alone) {
    glm::mat3 sum(0.0F);
    float whole = 0.0F;
    for (const auto& [matrix, share] : shares) {
        sum += matrix * share;
        whole += share;
    }
    return whole > 0.0F ? sum / whole : alone;
}

/**
 * From the points of a clip or a box to the figure's plane, one matrix for each vertex.
 **/
std::vector<glm::mat3> placings(const v3d::brep::BRep& geometry, const std::vector<flat::Mesh::Bind>& binds, const glm::mat3& own, const Stands& stands) {
    std::map<v3d::brep::Index, glm::mat3> bound;
    for (const flat::Mesh::Bind& bind : binds) {
        bound[*v3d::brep::weight::groupNamed(geometry, bind.group)] = stands.at(bind.joint) * bind.matrix;
    }
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    std::vector<glm::mat3> made;
    for (std::size_t vertex = 0; vertex < geometry.vertexCount(); vertex++) {
        Shares shares;
        for (const v3d::brep::weight::Influence& each : weights == nullptr ? v3d::brep::weight::Influences() : (*weights)[vertex]) {
            if (const auto joint = bound.find(each.group); joint != bound.end()) {
                shares.emplace_back(joint->second, each.weight);
            }
        }
        made.push_back(blended(shares, own));
    }
    return made;
}

/**
 * From the controls of a path to the figure's plane.
 **/
std::vector<glm::mat3> placings(const outline::Path& path, std::size_t points, const glm::mat3& own, const Stands& stands) {
    std::map<std::int64_t, glm::mat3> bound;
    for (const outline::Path::Bind& bind : path.binds) {
        bound[bind.joint] = stands.at(bind.joint) * bind.matrix;
    }
    std::vector<glm::mat3> made(points * outline::Path::CONTROLS, own);
    for (std::size_t control = 0; control < path.influences.size() && control < made.size(); control++) {
        Shares shares;
        for (const outline::Path::Influence& each : path.influences[control]) {
            if (const auto joint = bound.find(each.joint); joint != bound.end()) {
                shares.emplace_back(joint->second, each.weight);
            }
        }
        made[control] = blended(shares, own);
    }
    return made;
}

/**
 * From the space of each control of an attachment to the figure's plane.
 * @param own where the joint of its slot stands
 **/
std::vector<glm::mat3> placingsOf(const flat::Attachment& attachment, const glm::mat3& own, const Stands& stands) {
    if (const auto* const clip = std::get_if<outline::Clipping>(&attachment.shape)) {
        return placings(*clip->geometry, clip->binds, own, stands);
    }
    if (const auto* const box = std::get_if<outline::BoundingBox>(&attachment.shape)) {
        return placings(*box->geometry, box->binds, own, stands);
    }
    if (const auto* const path = std::get_if<outline::Path>(&attachment.shape)) {
        return placings(*path, outline::pointCount(attachment), own, stands);
    }
    return { own };
}

/**
 * The control a point of an attachment is, or one of its handles.
 **/
std::size_t controlAt(const flat::Attachment& attachment, const outline::Spot& at, std::optional<v3d::curve::Side> side) {
    if (!std::holds_alternative<outline::Path>(attachment.shape)) {
        return at.point;
    }
    std::size_t place = 1;
    if (side) {
        place = *side == v3d::curve::Side::Left ? 0 : 2;
    }
    return (at.point * outline::Path::CONTROLS) + place;
}

/**
 * The point a chosen part of a figure is, or the point it is a handle of. None when the figure has
 * no such part.
 **/
std::optional<outline::Spot> spotOf(const flat::Setup& setup, scene::item::Component kind, v3d::brep::Index part) {
    if (kind == scene::item::Component::Vertex) {
        return outline::pointAt(setup, part);
    }
    return outline::handleAt(setup, part).transform([](const outline::Grip& grip) { return grip.at; });
}

/**
 * Where each joint of a figure stands in its plane.
 **/
Stands standsOf(const scene::FlatJoints& joints, const scene::evaluation::Evaluation& evaluation) {
    Stands stands;
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        stands[joint->documentId()] = evaluation.placed(joint->id()).flat.value_or(scene::evaluation::Placed::Flat()).joint;
    }
    return stands;
}

/**
 * The joints whose slots have points to move, which are the selected ones, or all of a selected
 * figure's.
 **/
std::set<std::int64_t> openJoints(const flat::Figure& figure, const scene::FlatJoints& joints) {
    std::set<std::int64_t> open;
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        if (figure.selected() || joint->selected()) {
            open.insert(joint->documentId());
        }
    }
    return open;
}

/**
 * The chosen points or handles of one figure that can be moved.
 *
 * @param chosen their numbers in the figure
 **/
FigurePart partOf(const scene::Scene& scene, const boost::shared_ptr<flat::Figure>& figure, scene::item::Component kind, const std::vector<v3d::brep::Index>& chosen,
    const scene::evaluation::Evaluation& evaluation) {
    const flat::Setup& setup = figure->setup();
    const scene::FlatJoints joints = scene::flatJoints(scene, figure);
    const Stands stands = standsOf(joints, evaluation);
    const std::set<std::int64_t> open = openJoints(*figure, joints);
    FigurePart part{ .figure = figure, .world = evaluation.placed(figure->id()).world };
    for (const v3d::brep::Index each : chosen) {
        const std::optional<outline::Spot> at = spotOf(setup, kind, each);
        if (!at) {
            continue;
        }
        const flat::Attachment& attachment = setup.attachments[at->attachment];
        const flat::Slot* const slot = setup.slot(attachment.slot);
        if (slot == nullptr || !open.contains(slot->joint)) {
            continue;
        }
        (kind == scene::item::Component::Vertex ? part.points : part.handles).push_back(each);
        std::vector<glm::mat4>& controls = part.controls[at->attachment];
        if (controls.empty()) {
            for (const glm::mat3& placing : placingsOf(attachment, stands.at(slot->joint), stands)) {
                controls.push_back(part.world * flat::inSpace(placing));
            }
        }
    }
    return part;
}

};  // namespace

/**
 **/
std::vector<FigurePart> FigurePart::selected(const scene::Scene& scene, scene::item::Component kind, const scene::evaluation::Evaluation& evaluation) {
    std::vector<FigurePart> parts;
    if (kind != scene::item::Component::Vertex && kind != scene::item::Component::Handle) {
        return parts;
    }
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<flat::Figure> figure = scene::item::as<flat::Figure>(item);
        if (!figure) {
            continue;
        }
        const std::vector<v3d::brep::Index> chosen = scene.components().of(figure->id(), kind);
        if (chosen.empty()) {
            continue;
        }
        if (FigurePart part = partOf(scene, figure, kind, chosen, evaluation); !part.controls.empty()) {
            parts.push_back(std::move(part));
        }
    }
    return parts;
}

/**
 **/
std::vector<glm::vec3> FigurePart::positions() const {
    const flat::Setup& setup = figure->setup();
    std::vector<glm::vec3> found;
    const auto add = [&](const outline::Spot& at, std::optional<v3d::curve::Side> side) {
        const flat::Attachment& attachment = setup.attachments[at.attachment];
        const std::size_t control = controlAt(attachment, at, side);
        found.emplace_back(controls.at(at.attachment)[control] * glm::vec4(outline::controlOf(attachment, control), 0.0F, 1.0F));
    };
    for (const v3d::brep::Index point : points) {
        add(*outline::pointAt(setup, point), std::nullopt);
    }
    for (const v3d::brep::Index handle : handles) {
        const outline::Grip grip = *outline::handleAt(setup, handle);
        add(grip.at, grip.side);
    }
    return found;
}

/**
 **/
void FigurePart::reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved) const {
    flat::Setup setup = figure->setup();
    const auto place = [&](std::size_t attachment) {
        return [&moved, &places = controls.at(attachment)](std::size_t control, const glm::vec2& point) {
            return glm::vec2(moved(places[control], glm::vec3(point, 0.0F)));
        };
    };
    std::map<std::size_t, std::set<std::size_t>> chosen;
    for (const v3d::brep::Index point : points) {
        const outline::Spot at = *outline::pointAt(setup, point);
        chosen[at.attachment].insert(at.point);
    }
    for (const auto& [attachment, held] : chosen) {
        outline::movePoints(&setup.attachments[attachment], held, place(attachment));
    }
    for (const v3d::brep::Index handle : handles) {
        const outline::Grip grip = *outline::handleAt(setup, handle);
        outline::moveHandle(&setup.attachments[grip.at.attachment], grip.at.point, grip.side, place(grip.at.attachment));
    }
    // points the figure refuses stay where they were
    std::ignore = figure->setup(setup);
}

};  // namespace v3d::editor::manipulator
