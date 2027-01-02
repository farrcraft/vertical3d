/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Edit.h"

#include <api/brep/BRep.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/flat/Move.h>
#include <api/brep/flat/Recut.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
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
using Checked = std::expected<void, v3d::type::Failure>;
using flat::outline::Ends;

/**
 * An edit of a copy of a mesh's geometry, which says in the draft what it did.
 * @param mesh what the mesh is called in a message
 **/
using Edit = std::function<Checked(Change::Draft* draft, brep::BRep* geometry, const std::string& mesh)>;

/**
 * Why an attachment has no geometry to edit, or nothing for a mesh.
 **/
Checked editable(const flat::Setup& setup, const flat::Attachment& attachment) {
    if (const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment.shape)) {
        const flat::Attachment& source = *setup.attachment(linked->source);
        return v3d::type::fail(attachment.name + " is linked to " + source.name + " of the slot " + setup.slot(source.slot)->name + ", which is edited instead");
    }
    if (!std::holds_alternative<flat::Mesh>(attachment.shape)) {
        return v3d::type::fail(attachment.name + " is a " + std::string(attachment.kind()) + ", and only a mesh is edited");
    }
    return {};
}

/**
 * Edit the mesh a subject names. One that the edit leaves as it is keeps its geometry.
 **/
Change::Made edited(const Change::Subject& subject, const std::string& name, const Edit& edit) {
    return Change::ofRegion(subject, {}, name, [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        if (const Checked able = editable(draft->setup, *attachment); !able) {
            return able;
        }
        const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*attachment->geometry());
        const auto before = geometry->changes();
        return edit(draft, geometry.get(), "the mesh " + attachment->name).transform([&] {
            if (geometry->changes() != before) {
                attachment->geometry(geometry);
            }
            if (draft->chosen) {
                draft->chosen->attachment = attachment->id;
            }
        });
    });
}

std::string countedPoints(std::size_t count) {
    return document::counted(count, "point", "points");
}

std::string countedEdges(std::size_t count) {
    return document::counted(count, "fixed edge", "fixed edges");
}

/**
 * What to say of an edit that did or did not cut a mesh again.
 **/
std::string recut(const brep::flat::Recut& made) {
    return made.cut ? ". Its triangles were cut again" : "";
}

};  // namespace

/**
 **/
Change::Subject subjectOf(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<flat::Figure>& figure, const flat::Attachment& attachment) {
    flat::Setup setup = figure->setup();
    Change::Subject subject{ .scene = scene, .figure = figure, .slot = setup.slot(attachment.slot)->name, .region = attachment.name };
    const auto named = [&](std::int64_t skin) {
        const flat::Attachment* const found = scene::attachmentNamed(&setup, attachment.slot, attachment.name, skin);
        return found != nullptr && found->id == attachment.id;
    };
    if (!named(0)) {
        const auto holding = std::ranges::find_if(setup.skins, [&named](const flat::Skin& skin) { return named(skin.id); });
        subject.skin = holding == setup.skins.end() ? std::string() : holding->name;
    }
    return subject;
}

/**
 **/
Change::Made addPoints(const Change::Subject& subject, const std::vector<glm::vec2>& places) {
    return edited(subject, "add points", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) -> Checked {
        if (places.empty()) {
            return v3d::type::fail("there are no points to add");
        }
        return brep::flat::addPoints(*geometry, places).transform([&](const brep::flat::Recut& made) {
            draft->chosen = Change::Draft::Chosen{ .points = made.added };
            draft->said = "added " + countedPoints(places.size()) + " to " + mesh;
        });
    });
}

/**
 **/
Change::Made addPointOnEdge(const Change::Subject& subject, const Ends& ends, float share) {
    return edited(subject, "add point on edge", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) {
        return brep::flat::addPointOnEdge(*geometry, ends, share).transform([&](const brep::flat::Recut& made) {
            draft->chosen = Change::Draft::Chosen{ .points = made.added };
            draft->said = "added a point to " + mesh + " between points " + std::to_string(ends[0]) + " and " + std::to_string(ends[1]);
        });
    });
}

/**
 **/
Change::Made movePoints(const Change::Subject& subject, const std::vector<brep::flat::Move>& moves, bool imageStays) {
    return edited(subject, "move points", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) -> Checked {
        if (moves.empty()) {
            return v3d::type::fail("there are no points to move");
        }
        return (imageStays ? brep::flat::slidePoints(*geometry, moves) : brep::flat::movePoints(*geometry, moves)).transform([&](const brep::flat::Recut& made) {
            draft->said = "moved " + countedPoints(moves.size()) + " of " + mesh + (imageStays ? " under its image" : " with its image") + recut(made);
        });
    });
}

/**
 **/
Change::Made removePoints(const Change::Subject& subject, const std::vector<brep::Index>& points) {
    return edited(subject, "remove points", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) -> Checked {
        if (points.empty()) {
            return v3d::type::fail("there are no points to remove");
        }
        const std::size_t before = geometry->vertexCount();
        return brep::flat::removePoints(*geometry, points).transform([&](const brep::flat::Recut& made) {
            draft->chosen = Change::Draft::Chosen{};
            draft->said = "removed " + countedPoints(before - geometry->vertexCount()) + " from " + mesh +
                (made.released == 0 ? "" : " with " + countedEdges(made.released));
        });
    });
}

/**
 **/
Change::Made fixEdges(const Change::Subject& subject, const std::vector<Ends>& edges) {
    return edited(subject, "fix edges", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) -> Checked {
        if (edges.empty()) {
            return v3d::type::fail("there are no edges to fix");
        }
        return brep::flat::fixEdges(*geometry, edges).transform([&](const brep::flat::Recut& made) {
            draft->said = "gave " + mesh + " " + countedEdges(edges.size()) + recut(made);
        });
    });
}

/**
 **/
Change::Made drawEdge(const Change::Subject& subject, brep::Index from, const EdgeEnd& to) {
    return edited(subject, "draw edge", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) {
        const auto added = to.edge ? brep::flat::addPointOnEdge(*geometry, *to.edge, to.share) : brep::flat::addPoints(*geometry, { to.inside });
        return added.and_then([&](const brep::flat::Recut& made) {
            draft->chosen = Change::Draft::Chosen{ .points = made.added };
            return brep::flat::fixEdges(*geometry, { Ends{ from, made.added.front() } });
        }).transform([&](const brep::flat::Recut& /*made*/) {
            draft->said = "added a point to " + mesh + " with a fixed edge from point " + std::to_string(from);
        });
    });
}

/**
 **/
Change::Made releaseEdges(const Change::Subject& subject, const std::vector<Ends>& edges) {
    return edited(subject, "release edges", [&](Change::Draft* draft, brep::BRep* geometry, const std::string& mesh) -> Checked {
        if (edges.empty()) {
            return v3d::type::fail("there are no edges to release");
        }
        const std::vector<Ends> ends = flat::outline::endsOf(*geometry);
        const std::vector<bool>* const marks = geometry->attributes().values<bool>(brep::flat::FIXED);
        std::vector<brep::Index> numbers;
        for (const Ends& each : edges) {
            const auto found = std::ranges::find(ends, Ends{ std::min(each[0], each[1]), std::max(each[0], each[1]) });
            const auto number = static_cast<std::size_t>(found - ends.begin());
            if (found == ends.end() || marks == nullptr || !(*marks)[number]) {
                return v3d::type::fail("no fixed edge joins points " + std::to_string(each[0]) + " and " + std::to_string(each[1]));
            }
            numbers.push_back(static_cast<brep::Index>(number));
        }
        return brep::flat::releaseEdges(*geometry, numbers).transform([&](bool /*changed*/) {
            draft->said = "released " + countedEdges(numbers.size()) + " of " + mesh;
        });
    });
}

};  // namespace v3d::editor::command::figure::mesh
