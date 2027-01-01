/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Crossing.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Coat.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Keeping.h>
#include <api/brep/weight/brush/Paint.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/figure/mesh/Joined.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/mesh/Bending.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "Canvas.h"
#include "Change.h"
#include "Coats.h"
#include "Layer.h"
#include "Painting.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::weight {

namespace {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
namespace brush = v3d::brep::weight::brush;

/**
 * The attachments that have the geometry of the meshes a figure shows.
 **/
std::set<std::int64_t> idsOf(const std::map<std::int64_t, Canvas::Places>& shown) {
    std::set<std::int64_t> ids;
    for (const auto& [id, places] : shown) {
        ids.insert(id);
    }
    return ids;
}

/**
 * Where a figure shows the meshes that welds join to one, or nothing for a mesh that none joins.
 **/
std::map<std::int64_t, Canvas::Places> besides(const figure::Change::Subject& part, std::int64_t painted) {
    const bool alone = figure::mesh::welded(part.figure->setup(), painted).size() == 1;
    return alone ? std::map<std::int64_t, Canvas::Places>() : scene::figure::mesh::shownAt(*part.scene, *part.figure);
}

const flat::Mesh& meshOf(const flat::Setup& setup, const Canvas::Piece& piece) {
    return std::get<flat::Mesh>(setup.attachment(piece.attachment)->shape);
}

/**
 * The bind of a mesh to the joint that a group follows, or nothing when it follows none.
 **/
std::optional<flat::Mesh::Bind> bindOf(const flat::Mesh& mesh, const std::string& group) {
    const auto found = std::ranges::find(mesh.binds, group, &flat::Mesh::Bind::group);
    return found == mesh.binds.end() ? std::nullopt : std::optional(*found);
}

/**
 * The layer of a group on the other side of the one a stroke paints. The joint it follows is that
 * of the group's opposite in the mesh painted, or else in another that is bound to both.
 **/
Layer opposite(const flat::Setup& setup, const Canvas& canvas, const Layer& first, const std::string& group) {
    Layer made{ .group = group, .bind = bindOf(meshOf(setup, canvas.painted()), group) };
    if (made.bind || !first.bind || brep::weight::groupNamed(*canvas.painted().geometry, group)) {
        return made;
    }
    for (const Canvas::Piece& piece : canvas.pieces()) {
        const flat::Mesh& mesh = meshOf(setup, piece);
        const auto own = std::ranges::find(mesh.binds, first.bind->joint, &flat::Mesh::Bind::joint);
        const std::optional<std::string> other = own == mesh.binds.end() ? std::nullopt : brep::weight::oppositeOf(own->group);
        if (std::optional<flat::Mesh::Bind> bind = other ? bindOf(mesh, *other) : std::nullopt) {
            bind->matrix = bind->matrix * flat::undone(piece.to);
            made.bind = bind;
            return made;
        }
    }
    return made;
}

/**
 * What a stroke paints, with its image across a mirror.
 * @param reflection the canvas matched across the plane, or null to match it here
 **/
std::expected<std::vector<Layer>, v3d::type::Failure> layersOf(const flat::Setup& setup, const Canvas& canvas, const Painting& painting,
    const std::vector<float>& shares, const brush::Reflection* reflection) {
    std::vector<Layer> layers{ { .group = painting.group, .bind = bindOf(meshOf(setup, canvas.painted()), painting.group), .shares = shares } };
    if (!painting.mirror) {
        return layers;
    }
    std::optional<brush::Reflection> made;
    if (reflection == nullptr) {
        std::expected<brush::Reflection, v3d::type::Failure> matched = brush::Reflection::of(*canvas.modelled(), *painting.mirror);
        if (!matched) {
            return std::unexpected(matched.error());
        }
        reflection = &made.emplace(std::move(*matched));
    }
    const std::vector<float> image = reflection->across(shares);
    const bool any = std::ranges::any_of(image, [](float share) { return share > 0.0F; });
    if (!any) {
        return layers;
    }
    const std::optional<std::string> across = brep::weight::oppositeOf(painting.group);
    if (!across) {
        std::ranges::transform(shares, image, layers.front().shares.begin(), [](float own, float other) { return std::max(own, other); });
        return layers;
    }
    layers.push_back(opposite(setup, canvas, layers.front(), *across));
    layers.back().shares = image;
    return layers;
}

/**
 * Where the group of a layer is in one mesh of a canvas. A mesh without one is given it, when the
 * brush can put weight in it.
 *
 * @param piece the mesh, which is the one painted or is joined to it
 * @param kind what the brush does, or nothing where the layer reaches no point of the mesh
 * @param mesh the same, which is bound to the layer's joint when it is not
 * @return the place, or nothing where the mesh is left out
 **/
std::expected<std::optional<brep::Index>, v3d::type::Failure> placeIn(const Canvas::Piece& piece, bool painted, const Layer& layer,
    const std::optional<brush::Brush::Kind>& kind, brep::BRep* geometry, flat::Mesh* mesh) {
    using Place = std::optional<brep::Index>;
    if (painted) {
        if (const Place place = brep::weight::groupNamed(*geometry, layer.group)) {
            return place;
        }
    } else {
        const auto bind = layer.bind ? std::ranges::find(mesh->binds, layer.bind->joint, &flat::Mesh::Bind::joint) : mesh->binds.end();
        if (bind != mesh->binds.end()) {
            return brep::weight::groupNamed(*geometry, bind->group);
        }
        if (!layer.bind || kind == brush::Brush::Kind::Remove || kind == brush::Brush::Kind::Smooth) {
            return Place();
        }
    }
    if (!kind) {
        return Place();
    }
    const std::unordered_set<std::string> taken(geometry->groups().begin(), geometry->groups().end());
    const std::string group = scene::Scene::unused(layer.group, taken);
    if (layer.bind) {
        mesh->binds.push_back({ .group = group, .joint = layer.bind->joint, .matrix = layer.bind->matrix * piece.to });
    }
    return brep::weight::addGroup(*geometry, group).transform([](brep::Index place) { return Place(place); });
}

/**
 * Take out the joints a mesh was bound to for a stroke that gave no point a weight on them.
 * @param bound how many it was bound to before
 **/
std::expected<void, v3d::type::Failure> unbindUnused(std::size_t bound, brep::BRep* geometry, flat::Mesh* mesh) {
    for (std::size_t each = mesh->binds.size(); each > bound; each--) {
        const brep::Index group = *brep::weight::groupNamed(*geometry, mesh->binds[each - 1].group);
        bool used = false;
        for (brep::Index point = 0; point < geometry->vertexCount() && !used; point++) {
            used = brep::weight::weightOf(*geometry, point, group) > 0.0F;
        }
        if (used) {
            continue;
        }
        mesh->binds.erase(mesh->binds.begin() + static_cast<std::ptrdiff_t>(each - 1));
        if (const auto removed = brep::weight::removeGroup(*geometry, group); !removed) {
            return removed;
        }
    }
    return {};
}

/**
 * The names of the groups that a stroke leaves alone in one mesh of a canvas.
 *
 * A group of the mesh painted is locked by its name. Another mesh's is locked with the one that
 * follows its joint there, and by its own name where none does.
 **/
std::vector<std::string> lockedIn(const flat::Setup& setup, const Canvas& canvas, const Canvas::Piece& piece, const std::vector<std::string>& locked) {
    if (piece.attachment == canvas.painted().attachment) {
        std::vector<std::string> own = locked;
        std::erase_if(own, [&](const std::string& name) {
            // a group that only a mesh joined to this one has is locked there
            return !brep::weight::groupNamed(*piece.geometry, name) && std::ranges::any_of(canvas.pieces(), [&name](const Canvas::Piece& each) {
                return brep::weight::groupNamed(*each.geometry, name).has_value();
            });
        });
        return own;
    }
    const auto isLocked = [&locked](const std::string& name) { return std::ranges::find(locked, name) != locked.end(); };
    const std::vector<flat::Mesh::Bind>& binds = meshOf(setup, canvas.painted()).binds;
    std::vector<std::string> own;
    for (const std::string& group : piece.geometry->groups()) {
        const std::optional<flat::Mesh::Bind> bind = bindOf(meshOf(setup, piece), group);
        const auto there = bind ? std::ranges::find(binds, bind->joint, &flat::Mesh::Bind::joint) : binds.end();
        if (isLocked(there == binds.end() ? group : there->group)) {
            own.push_back(group);
        }
    }
    return own;
}

/**
 * The shares of a layer at the points of one mesh of a canvas that no weld holds, and 0 at the
 * rest.
 * @param outside receives the points reached that a weld holds to a mesh that is not in the canvas
 **/
std::vector<float> freeShares(const Canvas& canvas, const Canvas::Piece& piece, const Layer& layer, std::set<brep::Index>* outside) {
    const auto first = layer.shares.begin() + static_cast<std::ptrdiff_t>(piece.first);
    std::vector<float> shares(first, first + static_cast<std::ptrdiff_t>(piece.geometry->vertexCount()));
    for (std::size_t point = 0; point < piece.holders.size(); point++) {
        const std::int64_t holder = piece.holders[point];
        if (holder == 0 || shares[point] <= 0.0F) {
            continue;
        }
        shares[point] = 0.0F;
        if (std::ranges::find(canvas.pieces(), holder, &Canvas::Piece::attachment) == canvas.pieces().end()) {
            outside->insert(static_cast<brep::Index>(point));
        }
    }
    return shares;
}

/**
 * What a stroke left out of one mesh of a canvas, as a sentence.
 * @param outside points that a weld holds to a mesh that is not in the canvas
 **/
std::string leftOut(const flat::Setup& setup, const flat::Attachment& attachment, const std::vector<brush::Coat>& coats, const std::set<brep::Index>& outside) {
    if (outside.empty()) {
        return {};
    }
    // with a free point among them it is no refusal, and counts what was left out
    std::vector<brep::Index> points(outside.begin(), outside.end());
    for (std::size_t point = 0; point < coats.front().shares.size(); point++) {
        const bool painted = std::ranges::any_of(coats, [point](const brush::Coat& coat) { return coat.shares[point] > 0.0F; });
        if (painted) {
            points.push_back(static_cast<brep::Index>(point));
        }
    }
    const std::expected<figure::mesh::Freed, v3d::type::Failure> freed = figure::mesh::freeOf(setup, attachment, points);
    return freed ? freed->said : ". " + freed.error().reason;
}

/**
 * Paint one mesh of a canvas.
 * @param attachment the mesh, which receives a copy of its geometry when a weight changes
 * @return in words, the points that were painted, and a sentence of those that a weld holds to a
 *         mesh that is not painted. Each is empty when there are none
 **/
std::expected<std::pair<std::string, std::string>, v3d::type::Failure> paintPiece(const flat::Setup& setup, const Canvas& canvas,
    const Canvas::Piece& piece, const std::vector<Layer>& layers, const Painting& painting, const Change::Subject& subject, flat::Attachment* attachment) {
    flat::Mesh mesh = std::get<flat::Mesh>(attachment->shape);
    const boost::shared_ptr<brep::BRep> geometry = boost::make_shared<brep::BRep>(*mesh.geometry);
    const std::size_t bound = mesh.binds.size();
    const bool own = piece.attachment == canvas.painted().attachment;
    Painting settings = painting;
    settings.locked = lockedIn(setup, canvas, piece, painting.locked);
    const std::expected<brush::Keeping, v3d::type::Failure> keeping = keepingOf(subject, *geometry, settings);
    if (!keeping) {
        return std::unexpected(keeping.error());
    }
    std::set<brep::Index> outside;
    std::vector<brush::Coat> coats;
    for (const Layer& layer : layers) {
        const std::vector<float> shares = freeShares(canvas, piece, layer, &outside);
        const bool any = std::ranges::any_of(shares, [](float share) { return share > 0.0F; });
        // a group the stroke does not reach here is painted all the same, as it is on one mesh
        const auto place = placeIn(piece, own, layer, any ? std::optional(painting.brush.kind) : std::nullopt, geometry.get(), &mesh);
        if (!place) {
            return std::unexpected(place.error());
        }
        if (*place) {
            coats.push_back({ .group = **place, .shares = shares });
        }
    }
    std::pair<std::string, std::string> said;
    if (coats.empty()) {
        return said;
    }
    const auto done = brush::paint(*geometry, coats, painting.brush, *keeping).and_then([&](bool /*changed*/) { return unbindUnused(bound, geometry.get(), &mesh); });
    if (!done) {
        return std::unexpected(done.error());
    }
    said.second = leftOut(setup, *attachment, coats, outside);
    if (const std::size_t count = reached(coats); count > 0) {
        said.first = document::counted(count, "point", "points") + " of " + attachment->name;
    }
    if (geometry->groups() != mesh.geometry->groups() || geometry->attributes() != mesh.geometry->attributes()) {
        mesh.geometry = geometry;
        attachment->shape = mesh;
    }
    return said;
}

/**
 * Why a stroke that reaches no point but held ones paints nothing, which names the meshes that
 * weigh them.
 **/
v3d::type::Failure heldBy(const flat::Setup& setup, const Canvas& canvas, const std::vector<Layer>& layers) {
    for (const Canvas::Piece& piece : canvas.pieces()) {
        std::vector<brep::Index> points;
        for (brep::Index point = 0; point < piece.geometry->vertexCount(); point++) {
            const bool touched = std::ranges::any_of(layers, [&](const Layer& layer) { return layer.shares[piece.first + point] > 0.0F; });
            if (touched) {
                points.push_back(point);
            }
        }
        if (const auto freed = figure::mesh::freeOf(setup, *setup.attachment(piece.attachment), points); !freed) {
            return freed.error();
        }
    }
    return { .reason = "the stroke reaches no point", .place = {} };
}

};  // namespace

/**
 **/
std::expected<brush::Stroke, v3d::type::Failure> begun(const figure::Change::Subject& part, const brush::Brush& brush, const std::optional<brush::Eye>& eye) {
    flat::Setup setup = part.figure->setup();
    return figure::Change::regionOf(&setup, part).and_then([&](const flat::Attachment* attachment) {
        return scene::figure::mesh::bent(*part.scene, *part.figure, *attachment).and_then([&](const boost::shared_ptr<brep::BRep>& bent) {
            const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment->shape);
            const std::int64_t painted = linked == nullptr ? attachment->id : linked->source;
            const std::map<std::int64_t, Canvas::Places> shown = besides(part, painted);
            const Canvas canvas(setup, painted, idsOf(shown));
            Canvas::Places places;
            for (const Canvas::Piece& piece : canvas.pieces()) {
                if (piece.attachment == painted) {
                    for (brep::Index point = 0; point < bent->vertexCount(); point++) {
                        places.emplace_back(bent->vertex(point)->point());
                    }
                } else {
                    const Canvas::Places& own = shown.at(piece.attachment);
                    places.insert(places.end(), own.begin(), own.end());
                }
            }
            return brush::Stroke::on(*canvas.at(places), part.scene->evaluate().placed(part.figure->id()).world, brush, eye);
        });
    });
}

/**
 **/
Change::Made paintPart(const Change::Subject& subject, const Painting& painting, const std::vector<float>& shares, const brush::Reflection* reflection,
    const Canvas* given) {
    return Change::of(figure::Change::make(*subject.part, {}, "paint weights", [&](figure::Change::Draft* draft) -> std::expected<void, v3d::type::Failure> {
        const std::expected<const flat::Attachment*, v3d::type::Failure> held = subject.attachment();
        if (!held) {
            return std::unexpected(held.error());
        }
        const flat::Setup before = draft->setup;
        const std::int64_t id = (*held)->id;
        std::optional<Canvas> made;
        const Canvas& canvas = given == nullptr ? made.emplace(before, id, idsOf(besides(*subject.part, id))) : *given;
        if (const auto place = subject.placeOf(*canvas.painted().geometry, painting.group); !place) {
            return std::unexpected(place.error());
        }
        if (shares.size() != canvas.size()) {
            return v3d::type::fail("a stroke gives " + std::to_string(shares.size()) + " shares to a mesh of " + std::to_string(canvas.size()) + " vertices");
        }
        const std::expected<std::vector<Layer>, v3d::type::Failure> layers = layersOf(before, canvas, painting, shares, reflection);
        if (!layers) {
            return std::unexpected(layers.error());
        }
        const auto reaches = [](const std::vector<float>& each) { return std::ranges::any_of(each, [](float share) { return share > 0.0F; }); };
        const bool any = std::ranges::any_of(*layers, [&](const Layer& layer) { return reaches(layer.shares); });
        const bool free = std::ranges::any_of(*layers, [&canvas](const Layer& layer) { return canvas.free(layer.shares); });
        if (any && !free) {
            return std::unexpected(heldBy(before, canvas, *layers));
        }
        std::string counts;
        std::string left;
        for (const Canvas::Piece& piece : canvas.pieces()) {
            flat::Attachment& attachment = *std::ranges::find(draft->setup.attachments, piece.attachment, &flat::Attachment::id);
            const auto said = paintPiece(before, canvas, piece, *layers, painting, subject, &attachment);
            if (!said) {
                return std::unexpected(said.error());
            }
            counts += (counts.empty() || said->first.empty() ? "" : " and ") + said->first;
            left += said->second;
        }
        draft->said = "painted " + counts + " in " + painting.group + (layers->size() == 1 ? "" : " and " + layers->back().group) + left;
        return {};
    }));
}

};  // namespace v3d::editor::command::weight
