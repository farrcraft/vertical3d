/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Automatic.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Bones.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/brep/weight/Spread.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/bone/Nearest.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/skin/Loose.h>
#include <vertical3d/src/command/skin/Shares.h>
#include <vertical3d/src/command/skin/Weighed.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <variant>
#include <vector>

#include "Freed.h"
#include "Joined.h"
#include "Seams.h"
#include "Weighable.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using brep::weight::Influences;
using Checked = std::expected<void, v3d::type::Failure>;
using scene::deform::Skinning;

/**
 * What a mesh is bound to, as a skin holds it.
 **/
Skinning skinningOf(const std::vector<flat::Mesh::Bind>& binds) {
    Skinning made;
    made.binds.reserve(binds.size());
    for (const flat::Mesh::Bind& bind : binds) {
        made.binds.push_back({ .group = bind.group, .joint = bind.joint, .matrix = flat::inSpace(bind.matrix) });
    }
    return made;
}

/**
 * The bone of each joint that may take points, by the joint's own length, as it stood at the bind.
 **/
std::vector<brep::weight::Bones::Segment> bonesOf(const scene::Scene& scene, const std::vector<flat::Mesh::Bind>& binds, const skin::Shares& shares) {
    std::vector<brep::weight::Bones::Segment> bones;
    bones.reserve(shares.followers().size());
    for (const skin::Shares::Follower& follower : shares.followers()) {
        const auto item = std::ranges::find_if(scene.items(), [&follower](const auto& each) { return each->documentId() == follower.joint; });
        const boost::shared_ptr<flat::Joint> joint = item == scene.items().end() ? nullptr : scene::item::as<flat::Joint>(*item);
        const flat::Mesh::Bind& bind = *std::ranges::find(binds, follower.joint, &flat::Mesh::Bind::joint);
        bones.push_back(bone::along(joint ? joint->length() : 0.0F, flat::undone(bind.matrix)));
    }
    return bones;
}

/**
 * Give points to the joint nearest each, which takes what the locked groups leave.
 **/
Checked giveToNearest(brep::BRep* geometry, const std::vector<brep::Index>& points, const std::vector<brep::weight::Bones::Segment>& bones,
    const skin::Shares& shares, const std::vector<std::string>& locked) {
    brep::Attributes& attributes = geometry->attributes();
    if (attributes.find(brep::Attributes::WEIGHTS) == nullptr) {
        if (const auto added = attributes.add(brep::Attributes::WEIGHTS, brep::Domain::Point, brep::Type::Weights, geometry->vertexCount()); !added) {
            return std::unexpected(added.error());
        }
    }
    std::vector<Influences>& lists = *attributes.values<Influences>(brep::Attributes::WEIGHTS);
    for (const brep::Index point : points) {
        float left = 1.0F;
        for (const brep::weight::Influence& influence : lists[point]) {
            left -= std::ranges::find(locked, geometry->groups()[influence.group]) == locked.end() ? 0.0F : influence.weight;
        }
        const brep::Index group = shares.followers()[bone::nearest(glm::vec2(geometry->vertex(point)->point()), bones)].groups.front();
        lists[point] = shares.share(lists[point], { { .group = group, .weight = std::max(left, 0.0F) } });
    }
    geometry->touch();
    return {};
}

};  // namespace

/**
 **/
std::expected<std::vector<skin::Weighed>, v3d::type::Failure> weighByJoints(const std::vector<Part>& parts, const scene::Scene& scene,
    const brep::weight::Spread& spread) {
    std::vector<skin::Piece> pieces;
    pieces.reserve(parts.size());
    for (const Part& part : parts) {
        pieces.push_back({ .geometry = part.geometry, .skinning = skinningOf(part.binds), .weighing = part.weighing, .placed = flat::inSpace(part.placed) });
    }
    std::expected<std::vector<skin::Weighed>, v3d::type::Failure> done = skin::weighByJoints(pieces, scene, spread);
    if (!done) {
        return done;
    }
    for (std::size_t each = 0; each < parts.size(); each++) {
        const Part& part = parts[each];
        if ((*done)[each].unreached.empty()) {
            continue;
        }
        const Checked given = skin::Shares::of(*part.geometry, pieces[each].skinning, part.weighing).and_then([&](const skin::Shares& shares) {
            return giveToNearest(part.geometry, (*done)[each].unreached, bonesOf(scene, part.binds, shares), shares, part.weighing.locked);
        });
        if (!given) {
            return std::unexpected(given.error());
        }
    }
    return done;
}

/**
 **/
std::expected<std::string, v3d::type::Failure> weighLoose(const scene::Scene& scene, std::int64_t mesh, flat::Setup* setup) {
    std::vector<Part> parts;
    std::vector<boost::shared_ptr<brep::BRep>> copies;
    std::vector<flat::Attachment*> changed;
    for (const Joined& each : joined(*setup, mesh)) {
        flat::Attachment& attachment = *std::ranges::find(setup->attachments, each.attachment, &flat::Attachment::id);
        const std::vector<flat::Mesh::Bind>& binds = std::get<flat::Mesh>(attachment.shape).binds;
        std::vector<brep::Index> groups;
        groups.reserve(binds.size());
        for (const flat::Mesh::Bind& bind : binds) {
            groups.push_back(*brep::weight::groupNamed(*attachment.geometry(), bind.group));
        }
        const std::vector<brep::Index> points = skin::loose(*attachment.geometry(), groups);
        copies.push_back(points.empty() ? attachment.geometry() : boost::make_shared<brep::BRep>(*attachment.geometry()));
        changed.push_back(&attachment);
        parts.push_back({ .geometry = copies.back().get(), .binds = binds, .weighing = { .points = points }, .placed = each.to });
    }
    const bool none = std::ranges::all_of(parts, [](const Part& part) { return part.weighing.points.empty(); });
    if (none) {
        return std::string();
    }
    return weighByJoints(parts, scene, {}).transform([&](const std::vector<skin::Weighed>& weighed) {
        skin::Weighed whole;
        for (std::size_t each = 0; each < parts.size(); each++) {
            changed[each]->geometry(copies[each]);
            whole.unreached.insert(whole.unreached.end(), weighed[each].unreached.begin(), weighed[each].unreached.end());
        }
        return strayed(whole);
    });
}

/**
 **/
std::string strayed(const skin::Weighed& weighed) {
    const std::size_t count = weighed.unreached.size();
    if (count == 0) {
        return "";
    }
    return ". No joint reaches " + document::counted(count, "point", "points") + " through the mesh, so " +
        (count == 1 ? "it follows the nearest" : "each follows the nearest");
}

/**
 **/
Change::Made automatic(const Change::Subject& subject, const skin::Weighing& weighing) {
    return Change::ofRegion(subject, {}, "weigh by joints", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const auto held = weighable(draft->setup, *attachment);
        if (!held) {
            return std::unexpected(held.error());
        }
        const std::vector<flat::Mesh::Bind>& binds = (*held)->binds;
        if (binds.empty()) {
            return v3d::type::fail(attachment->name + " is bound to no joint");
        }
        if (weighing.points.empty()) {
            return v3d::type::fail("there are no points to weigh");
        }
        const std::expected<Freed, v3d::type::Failure> freed = freeOf(draft->setup, *attachment, weighing.points);
        if (!freed) {
            return std::unexpected(freed.error());
        }
        const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*attachment->geometry());
        std::vector<Part> parts;
        std::size_t place = 0;
        for (const Joined& each : joined(draft->setup, attachment->id)) {
            const flat::Attachment& other = *draft->setup.attachment(each.attachment);
            if (other.id == attachment->id) {
                place = parts.size();
                parts.push_back({ .geometry = geometry.get(), .binds = binds, .weighing = weighing });
                parts.back().weighing.points = freed->points;
            } else {
                // with no points to weigh, it is left as it is
                parts.push_back({ .geometry = other.geometry().get(), .binds = std::get<flat::Mesh>(other.shape).binds, .placed = each.to });
            }
        }
        return weighByJoints(parts, *subject.scene, weighing.spread).transform([&](const std::vector<skin::Weighed>& weighed) {
            const skin::Weighed& done = weighed[place];
            if (geometry->attributes() != attachment->geometry()->attributes()) {
                attachment->geometry(geometry);
            }
            draft->said = "weighed " + document::counted(freed->points.size(), "point", "points") + " of the mesh " + attachment->name + " by joints" +
                done.missed() + strayed(done) + freed->said;
        });
    });
}

};  // namespace v3d::editor::command::figure::mesh
