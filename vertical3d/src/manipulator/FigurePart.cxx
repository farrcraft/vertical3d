/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigurePart.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/flat/Move.h>
#include <api/brep/flat/Recut.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/curve/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Grip.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Spot.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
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
 * From the points of a mesh, a clip or a box to the figure's plane, one matrix for each vertex.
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
    if (const auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape)) {
        return placings(*mesh->geometry, mesh->binds, own, stands);
    }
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
 * The point a number is, or the point it is a handle of. None when the figure has no such part.
 **/
std::optional<outline::Spot> spotOf(const flat::Setup& setup, scene::item::Component kind, v3d::brep::Index part) {
    if (kind == scene::item::Component::Handle) {
        return outline::handleAt(setup, part).transform([](const outline::Grip& grip) { return grip.at; });
    }
    return outline::pointAt(setup, part);
}

/**
 * The points that some edges of a figure join, each once, rising.
 **/
std::vector<v3d::brep::Index> endsOf(const flat::Setup& setup, const std::vector<v3d::brep::Index>& edges) {
    std::set<v3d::brep::Index> ends;
    for (const outline::Edge& edge : outline::edgesAt(setup, edges)) {
        const v3d::brep::Index first = outline::firstPoint(setup, edge.attachment);
        ends.insert({ first + edge.ends[0], first + edge.ends[1] });
    }
    return { ends.begin(), ends.end() };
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
 * Where each joint of a figure stands in its plane at its rest, by document id.
 * @param joints each after its parent
 **/
Stands restsOf(const scene::Scene& scene, const scene::FlatJoints& joints) {
    Stands rests;
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        const boost::shared_ptr<scene::item::Item> above = scene.parent(joint->id());
        const auto parent = above ? rests.find(above->documentId()) : rests.end();
        rests[joint->documentId()] = flat::compose(joint->pose().rest, joint->pose().inherit, parent == rests.end() ? nullptr : &parent->second);
    }
    return rests;
}

/**
 * Whether a slot shows an attachment in the skin the figure wears.
 **/
bool shows(const flat::Setup& setup, const flat::Slot& slot, const flat::Attachment& attachment) {
    const auto givenBy = [&](const flat::Skin& skin) {
        const auto held = std::ranges::find_if(skin.attachments, [&](std::int64_t id) {
            const flat::Attachment* const each = setup.attachment(id);
            return each != nullptr && each->slot == slot.id && each->name == slot.shows;
        });
        return held == skin.attachments.end() ? std::int64_t{ 0 } : *held;
    };
    const std::int64_t own = givenBy(setup.shown());
    return (own == 0 ? givenBy(setup.skins.front()) : own) == attachment.id;
}

/**
 * The slot whose joint a mesh's points are moved on. It is the mesh's own, or that of a mesh linked
 * to it, and one that shows its attachment comes before one that does not.
 *
 * @param open the joints whose slots have points to move
 * @return the slot, or null when none of them is on such a joint
 **/
const flat::Slot* slotFor(const flat::Setup& setup, const flat::Attachment& mesh, const std::set<std::int64_t>& open) {
    std::vector<const flat::Attachment*> showing{ &mesh };
    for (const flat::Attachment& each : setup.attachments) {
        const auto* const linked = std::get_if<flat::LinkedMesh>(&each.shape);
        if (linked != nullptr && linked->source == mesh.id) {
            showing.push_back(&each);
        }
    }
    const flat::Slot* found = nullptr;
    for (const flat::Attachment* const each : showing) {
        const flat::Slot* const slot = setup.slot(each->slot);
        if (slot == nullptr || !open.contains(slot->joint)) {
            continue;
        }
        if (shows(setup, *slot, *each)) {
            return slot;
        }
        found = found == nullptr ? slot : found;
    }
    return found;
}

/**
 * What the points of an attachment follow that no joint bends.
 *
 * A linked mesh that is not bound starts where its source is with every joint at its rest, and goes
 * with the joint of its own slot.
 *
 * @param open the joints whose slots have points to move
 * @return nothing when the attachment stands on none of them
 **/
std::optional<glm::mat3> ownPlace(const scene::Scene& scene, const scene::FlatJoints& joints, const Stands& stands, const std::set<std::int64_t>& open,
    const flat::Setup& setup, const flat::Attachment& attachment) {
    const flat::Slot* const slot = setup.slot(attachment.slot);
    const auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape);
    if (mesh == nullptr) {
        return slot != nullptr && open.contains(slot->joint) ? std::optional(stands.at(slot->joint)) : std::nullopt;
    }
    const flat::Slot* const over = slotFor(setup, attachment, open);
    if (slot == nullptr || over == nullptr) {
        return std::nullopt;
    }
    if (!mesh->binds.empty() || over->joint == slot->joint) {
        return stands.at(slot->joint);
    }
    const Stands rests = restsOf(scene, joints);
    return stands.at(over->joint) * glm::inverse(rests.at(over->joint)) * rests.at(slot->joint);
}

/**
 * Put points of a mesh where a gesture has them, from the geometry it had when the gesture began.
 * @param imageStays whether the points slide over the image, or else take it along
 * @return nothing, or why it cannot have them, which leaves it as it is
 **/
std::expected<void, v3d::type::Failure> bend(const v3d::brep::BRep& was, const std::map<v3d::brep::Index, glm::vec2>& wanted, bool imageStays,
    flat::Attachment* mesh) {
    std::vector<v3d::brep::flat::Move> moves;
    moves.reserve(wanted.size());
    for (const auto& [point, to] : wanted) {
        moves.push_back({ .point = point, .to = to });
    }
    const boost::shared_ptr<v3d::brep::BRep> made = boost::make_shared<v3d::brep::BRep>(was);
    return (imageStays ? v3d::brep::flat::slidePoints(*made, moves) : v3d::brep::flat::movePoints(*made, moves))
        .transform([&](const v3d::brep::flat::Recut& /*recut*/) { mesh->geometry(made); });
}

/**
 * Give the meshes that take weights by a weld those they had when a gesture began, so that the
 * welds are applied to them and not to what an earlier move left.
 * @param moving the attachments whose points move, whose geometry is put where the gesture has it
 **/
void unsew(const flat::Setup& was, const std::map<std::size_t, std::set<std::size_t>>& moving, flat::Setup* setup) {
    for (std::size_t each = 0; each < setup->attachments.size() && each < was.attachments.size(); each++) {
        const auto* const before = std::get_if<flat::Mesh>(&was.attachments[each].shape);
        auto* const mesh = std::get_if<flat::Mesh>(&setup->attachments[each].shape);
        if (before != nullptr && mesh != nullptr && !before->welds.empty() && !moving.contains(each)) {
            mesh->geometry = before->geometry;
            mesh->binds = before->binds;
        }
    }
}

/**
 * The chosen points, edges or handles of one figure that can be moved.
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
    const bool edges = kind == scene::item::Component::Edge;
    if (edges) {
        part.edges = chosen;
    }
    std::set<std::size_t> closed;
    for (const v3d::brep::Index each : edges ? endsOf(setup, chosen) : chosen) {
        const std::optional<outline::Spot> at = spotOf(setup, kind, each);
        if (!at || closed.contains(at->attachment)) {
            continue;
        }
        if (!part.controls.contains(at->attachment)) {
            const flat::Attachment& attachment = setup.attachments[at->attachment];
            const std::optional<glm::mat3> own = ownPlace(scene, joints, stands, open, setup, attachment);
            if (!own) {
                closed.insert(at->attachment);
                continue;
            }
            std::vector<glm::mat4>& controls = part.controls[at->attachment];
            for (const glm::mat3& placing : placingsOf(attachment, *own, stands)) {
                controls.push_back(part.world * flat::inSpace(placing));
            }
        }
        (kind == scene::item::Component::Handle ? part.handles : part.points).push_back(each);
    }
    return part;
}

};  // namespace

/**
 **/
std::vector<FigurePart> FigurePart::selected(const scene::Scene& scene, scene::item::Component kind, const scene::evaluation::Evaluation& evaluation) {
    std::vector<FigurePart> parts;
    if (kind == scene::item::Component::Face) {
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
        glm::vec2 place = outline::controlOf(attachment, control);
        if (const auto mesh = wanted.find(at.attachment); mesh != wanted.end()) {
            const auto put = mesh->second.find(static_cast<v3d::brep::Index>(control));
            place = put == mesh->second.end() ? place : put->second;
        }
        found.emplace_back(controls.at(at.attachment)[control] * glm::vec4(place, 0.0F, 1.0F));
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
void FigurePart::reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved) {
    flat::Setup setup = figure->setup();
    if (!was) {
        was = setup;
    }
    refused.clear();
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
    unsew(*was, chosen, &setup);
    for (const auto& [attachment, held] : chosen) {
        flat::Attachment& moving = setup.attachments[attachment];
        if (!std::holds_alternative<flat::Mesh>(moving.shape)) {
            outline::movePoints(&moving, held, place(attachment));
            continue;
        }
        const flat::Attachment& before = was->attachments[attachment];
        std::map<v3d::brep::Index, glm::vec2>& there = wanted[attachment];
        for (const std::size_t vertex : held) {
            glm::vec2& at = there.try_emplace(static_cast<v3d::brep::Index>(vertex), outline::controlOf(before, vertex)).first->second;
            const glm::vec2 to = place(attachment)(vertex, at);
            // a joint scaled to nothing gives no place in its space
            if (std::isfinite(to.x) && std::isfinite(to.y)) {
                at = to;
            }
        }
        if (const auto bent = bend(*before.geometry(), there, imageStays, &moving); !bent) {
            refused = moving.name + " cannot take that shape. " + bent.error().reason;
        } else {
            // the geometry has the groups it began with, and so has each bind
            std::get<flat::Mesh>(moving.shape).binds = std::get<flat::Mesh>(before.shape).binds;
        }
    }
    for (const v3d::brep::Index handle : handles) {
        const outline::Grip grip = *outline::handleAt(setup, handle);
        outline::moveHandle(&setup.attachments[grip.at.attachment], grip.at.point, grip.side, place(grip.at.attachment));
    }
    if (const auto welded = command::figure::mesh::applyWelds(*was, &setup); !welded) {
        refused = welded.error().reason;
        return;
    }
    // points the figure refuses stay where they were
    std::ignore = figure->setup(setup);
}

/**
 **/
void FigurePart::reselect(scene::item::Components* components) const {
    if (was && !edges.empty()) {
        components->replace(figure->id(), scene::item::Component::Edge, outline::carried(*was, figure->setup(), edges));
    }
}

};  // namespace v3d::editor::manipulator
