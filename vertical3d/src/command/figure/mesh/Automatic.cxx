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
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/bone/Nearest.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/skin/Shares.h>
#include <vertical3d/src/command/skin/Weighed.h>
#include <vertical3d/src/command/skin/Weighing.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <variant>
#include <vector>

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

/**
 * The binds of a mesh that can be weighed, or why it cannot be.
 **/
std::expected<std::vector<flat::Mesh::Bind>, v3d::type::Failure> weighable(const flat::Setup& setup, const flat::Attachment& attachment) {
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment.shape)) {
        const flat::Attachment& source = *setup.attachment(linked->source);
        return v3d::type::fail(attachment.name + " is linked to " + source.name + " of the slot " + setup.slot(source.slot)->name + ", which is weighed instead");
    }
    const auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape);
    if (mesh == nullptr) {
        return v3d::type::fail(attachment.name + " is a " + std::string(attachment.kind()) + ", and only a mesh is weighed by its shape");
    }
    if (mesh->binds.empty()) {
        return v3d::type::fail(attachment.name + " is bound to no joint");
    }
    return mesh->binds;
}

};  // namespace

/**
 **/
std::expected<skin::Weighed, v3d::type::Failure> weighByJoints(brep::BRep* geometry, const scene::Scene& scene, const std::vector<flat::Mesh::Bind>& binds,
    const skin::Weighing& weighing) {
    const Skinning skinning = skinningOf(binds);
    std::expected<skin::Weighed, v3d::type::Failure> done = skin::weighByJoints(geometry, scene, skinning, weighing);
    if (!done || done->unreached.empty()) {
        return done;
    }
    const std::expected<skin::Shares, v3d::type::Failure> shares = skin::Shares::of(*geometry, skinning, weighing);
    if (!shares) {
        return std::unexpected(shares.error());
    }
    if (const Checked given = giveToNearest(geometry, done->unreached, bonesOf(scene, binds, *shares), *shares, weighing.locked); !given) {
        return std::unexpected(given.error());
    }
    return done;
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
        const auto binds = weighable(draft->setup, *attachment);
        if (!binds) {
            return std::unexpected(binds.error());
        }
        if (weighing.points.empty()) {
            return v3d::type::fail("there are no points to weigh");
        }
        const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*attachment->geometry());
        return weighByJoints(geometry.get(), *subject.scene, *binds, weighing).transform([&](const skin::Weighed& done) {
            if (geometry->attributes() != attachment->geometry()->attributes()) {
                attachment->geometry(geometry);
            }
            draft->said = "weighed " + document::counted(weighing.points.size(), "point", "points") + " of the mesh " + attachment->name + " by joints" +
                done.missed() + strayed(done);
        });
    });
}

};  // namespace v3d::editor::command::figure::mesh
