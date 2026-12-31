/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Meshes.h"

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Bones.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/bone/Nearest.h>
#include <vertical3d/src/command/figure/mesh/Automatic.h>
#include <vertical3d/src/command/figure/mesh/Built.h>
#include <vertical3d/src/command/skin/Loose.h>
#include <vertical3d/src/command/skin/Weighed.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "Change.h"
#include "Linking.h"
#include "Named.h"
#include "Records.h"
#include "Standing.h"
#include "Tracing.h"
#include "Weighing.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;
using Joints = std::vector<boost::shared_ptr<flat::Joint>>;

glm::vec2 moved(const glm::mat3& by, const glm::vec2& point) {
    return { by * glm::vec3(point, 1.0F) };
}

/**
 * What an attachment is, with its name.
 **/
std::string called(const flat::Attachment& attachment) {
    return "the " + std::string(attachment.kind()) + " " + attachment.name;
}

/**
 * The binds of an attachment with geometry of its own, or why it cannot be bound.
 **/
std::expected<std::vector<flat::Mesh::Bind>*, v3d::type::Failure> bindsOf(const flat::Setup& setup, flat::Attachment* attachment) {
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment->shape)) {
        const flat::Attachment& source = *setup.attachment(linked->source);
        return v3d::type::fail(attachment->name + " is linked to " + source.name + " of the slot " + setup.slot(source.slot)->name + ", which is bound instead");
    }
    return std::visit([attachment](auto& shape) -> std::expected<std::vector<flat::Mesh::Bind>*, v3d::type::Failure> {
        if constexpr (requires { shape.geometry; }) {
            return &shape.binds;
        } else {
            return v3d::type::fail(attachment->name + " is a " + std::string(attachment->kind()) + ", which has no points to bind");
        }
    }, attachment->shape);
}

/**
 * The attachment a linked mesh takes its shape from, when it is linked to one of a name.
 **/
std::expected<const flat::Attachment*, v3d::type::Failure> sourceOf(flat::Setup* setup, const Named& named) {
    const auto slot = std::ranges::find(setup->slots, named.slot, &flat::Slot::name);
    const flat::Skin* const skin = setup->skin(named.skin);
    if (skin == nullptr && !named.skin.empty()) {
        return v3d::type::fail("there is no skin called " + named.skin);
    }
    const flat::Attachment* const found = slot == setup->slots.end() ? nullptr
        : scene::attachmentNamed(setup, slot->id, named.region, skin == nullptr ? 0 : skin->id);
    if (found == nullptr) {
        return v3d::type::fail("there is no slot called " + named.slot + " with a region called " + named.region +
            (named.skin.empty() ? "" : " in the skin " + named.skin));
    }
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&found->shape)) {
        return setup->attachment(linked->source);
    }
    if (!std::holds_alternative<flat::Mesh>(found->shape)) {
        return v3d::type::fail(found->name + " is not a mesh");
    }
    return found;
}

/**
 * The joints something is to be bound to, each once, or a failure when one is not the figure's.
 **/
std::expected<Joints, v3d::type::Failure> jointsOf(const Change::Subject& subject, const Joints& given) {
    Joints named;
    for (const boost::shared_ptr<flat::Joint>& joint : given) {
        if (!joint || scene::figureWith(*subject.scene, joint) != subject.figure) {
            return v3d::type::fail((joint ? joint->name() : std::string("what was given")) + " is not a joint of " + subject.figure->name());
        }
        if (std::ranges::find(named, joint) == named.end()) {
            named.push_back(joint);
        }
    }
    return named;
}

/**
 * Where each joint stands, or why nothing can be bound there.
 * @param own the document id of the joint of the slot
 **/
std::expected<std::vector<Standing>, v3d::type::Failure> standing(const scene::Scene& scene, std::int64_t own, const Joints& joints) {
    const glm::mat3 stands = scene::standsAt(scene, own);
    std::vector<Standing> found;
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        const glm::mat3 placed = scene::standsAt(scene, joint->documentId());
        if (glm::determinant(placed) == 0.0F || glm::determinant(stands) == 0.0F) {
            return v3d::type::fail("nothing can be bound where " + joint->name() + " or the joint of its slot is scaled to nothing");
        }
        found.push_back({ .bind = joint->documentId() == own ? glm::mat3(1.0F) : flat::undone(placed) * stands, .placed = placed });
    }
    return found;
}

/**
 * The bone of each joint by its own length, in the figure's plane.
 * @param stands one for each joint, in their order
 **/
std::vector<brep::weight::Bones::Segment> bonesOf(const Joints& joints, const std::vector<Standing>& stands) {
    std::vector<brep::weight::Bones::Segment> bones;
    bones.reserve(joints.size());
    for (std::size_t each = 0; each < joints.size(); each++) {
        bones.push_back(bone::along(joints[each]->length(), stands[each].placed));
    }
    return bones;
}

/**
 * Bind each joint to its weight group, which is added to the geometry when it is not there.
 *
 * @param held the binds there were, whose groups the joints keep
 * @param stands one for each joint, in their order
 **/
std::expected<std::vector<flat::Mesh::Bind>, v3d::type::Failure> grouped(brep::BRep* geometry, const std::vector<flat::Mesh::Bind>& held, const Joints& joints,
    const std::vector<Standing>& stands) {
    std::vector<flat::Mesh::Bind> binds;
    std::unordered_set<std::string> taken;
    for (const flat::Mesh::Bind& bind : held) {
        taken.insert(bind.group);
    }
    for (const boost::shared_ptr<flat::Joint>& joint : joints) {
        const auto had = std::ranges::find(held, joint->documentId(), &flat::Mesh::Bind::joint);
        const std::string group = had == held.end() ? scene::Scene::unused(joint->rigName(), taken) : had->group;
        taken.insert(group);
        if (!brep::weight::groupNamed(*geometry, group)) {
            if (const auto added = brep::weight::addGroup(*geometry, group); !added) {
                return std::unexpected(added.error());
            }
        }
        binds.push_back({ .group = group, .joint = joint->documentId(), .matrix = stands[binds.size()].bind });
    }
    return binds;
}

/**
 * Give points wholly to the nearest joint.
 *
 * @param groups the weight group of each joint, in their order
 * @param bones one for each joint, in their order
 * @param own from the space of the points to the figure's plane, where they are measured
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the points, then who takes them
Checked assign(brep::BRep* geometry, const std::vector<brep::Index>& points, const std::vector<brep::Index>& groups,
    const std::vector<brep::weight::Bones::Segment>& bones, const glm::mat3& own) {
    std::vector<std::vector<brep::Index>> given(groups.size());
    for (const brep::Index id : points) {
        given[bone::nearest(moved(own, glm::vec2(geometry->vertex(id)->point())), bones)].push_back(id);
    }
    for (std::size_t each = 0; each < given.size(); each++) {
        const brep::Assigned done = given[each].empty() ? brep::Assigned(false) : brep::weight::set(*geometry, given[each], groups[each], 1.0F, {})
            .and_then([&](bool /*changed*/) { return brep::weight::normalize(*geometry, given[each], { groups[each] }); });
        if (!done) {
            return std::unexpected(done.error());
        }
    }
    return {};
}

/**
 * Bind the geometry of a mesh, a clip or a box to joints, and weigh the points that are in none of
 * their groups.
 *
 * @param held what it is bound to, which receives the new binds
 * @param stands one for each joint, in their order
 * @param own from the space of the points to the figure's plane
 * @return what there is to say of the points, to follow what was done
 **/
std::expected<std::string, v3d::type::Failure> bindGeometry(const scene::Scene& scene, flat::Attachment* attachment, std::vector<flat::Mesh::Bind>* held,
    const Joints& joints, const std::vector<Standing>& stands, const glm::mat3& own) {
    const boost::shared_ptr<brep::BRep> was = attachment->geometry();
    const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*was);
    std::expected<std::vector<flat::Mesh::Bind>, v3d::type::Failure> binds = grouped(geometry.get(), *held, joints, stands);
    if (!binds) {
        return std::unexpected(binds.error());
    }
    std::vector<brep::Index> groups;
    groups.reserve(binds->size());
    for (const flat::Mesh::Bind& bind : *binds) {
        groups.push_back(*brep::weight::groupNamed(*geometry, bind.group));
    }
    const std::vector<brep::Index> points = skin::loose(*geometry, groups);
    std::string said;
    Checked done;
    if (!points.empty() && std::holds_alternative<flat::Mesh>(attachment->shape)) {
        done = mesh::weighByJoints(geometry.get(), scene, *binds, { .points = points }).transform([&said](const skin::Weighed& weighed) {
            said = mesh::strayed(weighed);
        });
    } else if (!points.empty()) {
        done = assign(geometry.get(), points, groups, bonesOf(joints, stands), own);
    }
    if (!done) {
        return std::unexpected(done.error());
    }
    *held = std::move(*binds);
    // one that was bound as it is now keeps its geometry
    if (!points.empty() || geometry->groups() != was->groups()) {
        attachment->geometry(geometry);
    }
    return said;
}

/**
 * Bind a path to joints. A point with no influence on them is given wholly to the nearest, with
 * both its handles.
 *
 * @param stands one for each joint, in their order
 * @param own from the space of the points to the figure's plane, where they are measured
 **/
void bindPath(flat::outline::Path* path, const Joints& joints, const std::vector<Standing>& stands, const glm::mat3& own) {
    using flat::outline::Path;
    path->binds.clear();
    std::set<std::int64_t> bound;
    for (std::size_t each = 0; each < joints.size(); each++) {
        path->binds.push_back({ .joint = joints[each]->documentId(), .matrix = stands[each].bind });
        bound.insert(joints[each]->documentId());
    }
    const std::vector<v3d::curve::BezierPoint>& points = std::get<v3d::curve::Bezier>(path->curve.shape).points;
    path->influences.resize(points.size() * Path::CONTROLS);
    const std::vector<brep::weight::Bones::Segment> bones = bonesOf(joints, stands);
    for (std::size_t control = 0; control < path->influences.size(); control++) {
        std::vector<Path::Influence>& influences = path->influences[control];
        const auto follows = [&bound](const Path::Influence& each) { return bound.contains(each.joint) && each.weight > 0.0F; };
        if (std::ranges::none_of(influences, follows)) {
            const std::size_t nearest = bone::nearest(moved(own, glm::vec2(points[control / Path::CONTROLS].position)), bones);
            influences = { { .joint = joints[nearest]->documentId(), .weight = 1.0F } };
        }
    }
}

/**
 * Give one control of a path a weight on a joint.
 * @param whole whether its other joints then share the rest. One with no other stays wholly the
 *        joint's, unless it is taken from it
 **/
void weigh(std::vector<flat::outline::Path::Influence>* influences, std::int64_t joint, float weight, bool whole) {
    using Influence = flat::outline::Path::Influence;
    std::erase_if(*influences, [joint](const Influence& each) { return each.joint == joint; });
    float rest = 0.0F;
    for (const Influence& each : *influences) {
        rest += each.weight;
    }
    if (whole && rest > 0.0F) {
        for (Influence& each : *influences) {
            each.weight *= (1.0F - weight) / rest;
        }
    }
    influences->push_back({ .joint = joint, .weight = whole && rest <= 0.0F && weight > 0.0F ? 1.0F : weight });
    std::erase_if(*influences, [](const Influence& each) { return each.weight <= 0.0F; });
}

/**
 * Weigh points of a path, each with both its handles.
 **/
Checked weighPath(flat::outline::Path* path, const Weighing& weighing) {
    using flat::outline::Path;
    const std::set<brep::Index> points(weighing.points.begin(), weighing.points.end());
    const std::size_t count = path->influences.size() / Path::CONTROLS;
    if (!points.empty() && *points.rbegin() >= count) {
        return v3d::type::fail("there is no point " + std::to_string(*points.rbegin()) + ", and the path has " + std::to_string(count));
    }
    if (!std::isfinite(weighing.weight)) {
        return v3d::type::fail("a weight is a finite number");
    }
    for (const brep::Index point : points) {
        for (std::size_t control = 0; control < Path::CONTROLS; control++) {
            weigh(&path->influences[(point * Path::CONTROLS) + control], weighing.joint->documentId(), glm::clamp(weighing.weight, 0.0F, 1.0F), weighing.whole);
        }
    }
    return {};
}

/**
 * Weigh vertices of a copy of an attachment's geometry, in the group of one of its binds.
 **/
Checked weighGeometry(flat::Attachment* attachment, const flat::Mesh::Bind& bind, const Weighing& weighing) {
    const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*attachment->geometry());
    const brep::Index group = *brep::weight::groupNamed(*geometry, bind.group);
    const auto complete = [&](bool /*changed*/) {
        return brep::weight::normalize(*geometry, weighing.points, { group })
            .and_then([&](bool /*shared*/) { return brep::weight::normalize(*geometry, weighing.points, {}); });
    };
    brep::Assigned done = brep::weight::set(*geometry, weighing.points, group, weighing.weight, {});
    if (weighing.whole) {
        done = done.and_then(complete);
    }
    return done.transform([&](bool /*changed*/) {
        if (geometry->attributes() != attachment->geometry()->attributes()) {
            attachment->geometry(geometry);
        }
    });
}

/**
 * The joints an attachment is bound to when none are named: those it has, or all of the figure's.
 **/
Joints defaults(const Change::Subject& subject, const flat::Attachment& attachment) {
    Joints joints = scene::flatJoints(*subject.scene, subject.figure);
    if (const std::set<std::int64_t> bound = attachment.joints(); !bound.empty()) {
        std::erase_if(joints, [&bound](const boost::shared_ptr<flat::Joint>& joint) { return !bound.contains(joint->documentId()); });
    }
    return joints;
}

};  // namespace

/**
 **/
Change::Made makeMesh(const Change::Subject& subject, const Tracing& tracing) {
    return Change::ofRegion(subject, {}, "make mesh", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const auto* const region = std::get_if<flat::Region>(&attachment->shape);
        if (region == nullptr) {
            return v3d::type::fail(attachment->name + " is a " + std::string(attachment->kind()) +
                (attachment->kind().ends_with("mesh") ? " already" : ", and only a region is made a mesh"));
        }
        return mesh::built(*region, tracing).transform([&](const boost::shared_ptr<brep::BRep>& geometry) {
            attachment->shape = flat::Mesh{ .geometry = geometry, .colour = region->colour, .images = region->images, .shown = region->shown };
            draft->said = "made the region " + subject.region + " a mesh of " + std::to_string(geometry->vertexCount()) + " points";
        });
    });
}

/**
 **/
Change::Made linkMesh(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Linking& linking) {
    const Change::Subject into{ .scene = subject.scene, .figure = subject.figure, .slot = linking.slot, .skin = linking.skin };
    return Change::ofSlot(into, project, "link mesh", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        const std::expected<const flat::Attachment*, v3d::type::Failure> source = sourceOf(&draft->setup, { .slot = subject.slot, .region = subject.region, .skin = subject.skin });
        if (!source) {
            return std::unexpected(source.error());
        }
        const auto& mesh = std::get<flat::Mesh>((*source)->shape);
        flat::LinkedMesh linked{ .source = (*source)->id, .colour = mesh.colour, .images = mesh.images, .shown = mesh.shown };
        const std::string from = (*source)->name;
        if (!linking.pictures.empty()) {
            Records records(*subject.scene, project->directory());
            const std::expected<std::vector<std::int64_t>, v3d::type::Failure> parts = records.wholes(linking.pictures, &draft->next);
            if (!parts) {
                return std::unexpected(parts.error());
            }
            linked.images = *parts;
            linked.shown = 0;
            draft->images = records.changes();
        }
        const std::string added = draft->add(slot->id, linking.name.empty() ? from : linking.name, linked);
        if (slot->shows.empty()) {
            slot->shows = added;
        }
        draft->said = "linked the mesh " + added + " of the slot " + linking.slot + " to " + from;
        return {};
    });
}

/**
 **/
Change::Made changeSource(const Change::Subject& subject, const Named& source) {
    return Change::ofRegion(subject, {}, "mesh source", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        auto* const linked = std::get_if<flat::LinkedMesh>(&attachment->shape);
        if (linked == nullptr) {
            return v3d::type::fail(attachment->name + " is not a linked mesh");
        }
        return sourceOf(&draft->setup, source).transform([&](const flat::Attachment* found) {
            linked->source = found->id;
            draft->said = "linked the mesh " + subject.region + " to " + found->name + " of the slot " + draft->setup.slot(found->slot)->name;
        });
    });
}

/**
 **/
Change::Made bindRegion(const Change::Subject& subject, const Joints& joints) {
    return Change::ofRegion(subject, {}, "bind region", [&](Change::Draft* draft, const flat::Slot* slot, flat::Attachment* attachment) -> Checked {
        auto* const path = std::get_if<flat::outline::Path>(&attachment->shape);
        const std::expected<std::vector<flat::Mesh::Bind>*, v3d::type::Failure> held = path == nullptr ? bindsOf(draft->setup, attachment) : nullptr;
        if (!held) {
            return std::unexpected(held.error());
        }
        const std::expected<Joints, v3d::type::Failure> chosen = jointsOf(subject, joints.empty() ? defaults(subject, *attachment) : joints);
        if (!chosen) {
            return std::unexpected(chosen.error());
        }
        const Joints& named = *chosen;
        const std::expected<std::vector<Standing>, v3d::type::Failure> stands = standing(*subject.scene, slot->joint, named);
        if (!stands) {
            return std::unexpected(stands.error());
        }
        draft->said = "bound " + called(*attachment) + " to " + std::to_string(named.size()) + (named.size() == 1 ? " joint" : " joints");
        const glm::mat3 own = scene::standsAt(*subject.scene, slot->joint);
        if (path != nullptr) {
            bindPath(path, named, *stands, own);
            return {};
        }
        return bindGeometry(*subject.scene, attachment, *held, named, *stands, own).transform([draft](const std::string& said) { draft->said += said; });
    });
}

/**
 **/
Change::Made unbindRegion(const Change::Subject& subject) {
    return Change::ofRegion(subject, {}, "unbind region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        draft->said = "unbound " + called(*attachment);
        if (auto* const path = std::get_if<flat::outline::Path>(&attachment->shape)) {
            path->binds.clear();
            return {};
        }
        return bindsOf(draft->setup, attachment).transform([](std::vector<flat::Mesh::Bind>* binds) { binds->clear(); });
    });
}

/**
 **/
Change::Made weighRegion(const Change::Subject& subject, const Weighing& weighing) {
    return Change::ofRegion(subject, {}, "region weights", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        auto* const path = std::get_if<flat::outline::Path>(&attachment->shape);
        const std::expected<std::vector<flat::Mesh::Bind>*, v3d::type::Failure> binds = path == nullptr ? bindsOf(draft->setup, attachment) : nullptr;
        if (!binds) {
            return std::unexpected(binds.error());
        }
        const std::string joint = weighing.joint ? weighing.joint->name() : std::string("what was given");
        const std::int64_t id = weighing.joint ? weighing.joint->documentId() : 0;
        if (!attachment->joints().contains(id)) {
            return v3d::type::fail(subject.region + " is not bound to " + joint);
        }
        draft->said = "gave " + std::to_string(weighing.points.size()) + (weighing.points.size() == 1 ? " point" : " points") + " of " + subject.region +
            " a weight on " + joint;
        return path != nullptr ? weighPath(path, weighing) : weighGeometry(attachment, *std::ranges::find(**binds, id, &flat::Mesh::Bind::joint), weighing);
    });
}

};  // namespace v3d::editor::command::figure
