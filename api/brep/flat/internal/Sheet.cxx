/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Sheet.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Surface.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/flat/Cut.h>
#include <api/brep/flat/Edit.h>
#include <api/brep/flat/Recut.h>
#include <api/brep/flat/Shape.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::flat::internal {

namespace {

using Checked = std::expected<void, v3d::type::Failure>;

/**
 * Which way three points turn: above 0 from x toward y, below 0 the other way, and 0 for points
 * in a line. The sign is exact unless the points' sizes are very far apart.
 **/
double turn(const glm::dvec2& first, const glm::dvec2& second, const glm::dvec2& third) {
    return ((second.x - first.x) * (third.y - first.y)) - ((second.y - first.y) * (third.x - first.x));
}

/**
 * The two ends of an edge, the lower first.
 **/
std::pair<Index, Index> ordered(Index first, Index second) {
    return { std::min(first, second), std::max(first, second) };
}

};  // namespace

/**
 **/
Sheet::Sheet(const BRep& mesh) :
    mesh_(&mesh),
    there_(mesh.vertexCount(), 0),
    corners_(mesh.vertexCount(), INVALID_ID) {
}

/**
 **/
std::unexpected<v3d::type::Failure> Sheet::refuse(std::string_view reason) {
    return v3d::type::fail(std::format("Could not edit the mesh: {}", reason));
}

/**
 **/
std::expected<Sheet, v3d::type::Failure> Sheet::of(const BRep& mesh) {
    Sheet sheet(mesh);
    if (mesh.faceCount() == 0) {
        return refuse("it has no face");
    }
    for (Index vertex = 0; vertex < mesh.vertexCount(); ++vertex) {
        const glm::vec3 point = mesh.vertex(vertex)->point();
        if (point.z != 0.0F) {
            return refuse(std::format("point {} is not in the plane z = 0", vertex));
        }
        sheet.points_.emplace_back(point);
    }
    const std::optional<int> winds = facing(mesh, true);
    if (!winds) {
        return refuse("it folds over itself or has no area");
    }
    sheet.facing_ = *winds;
    std::map<Index, Index> next;
    if (const Checked read = markable(mesh).and_then([&] { return sheet.readFaces(&next); })
            .and_then([&] { return sheet.oneValueEach(); })
            .and_then([&] { return sheet.readOutlines(std::move(next)); }); !read) {
        return std::unexpected(read.error());
    }
    sheet.readFixed();
    return sheet;
}

/**
 **/
std::optional<int> Sheet::facing(const BRep& mesh, bool flattened) {
    int found = 0;
    for (Index face = 0; face < mesh.faceCount(); ++face) {
        for (const std::array<Index, 3>& triangle : triangulateFace(mesh, face)) {
            const auto at = [&](std::size_t corner) { return glm::dvec2(mesh.vertex(triangle[corner])->point()); };
            const double turned = turn(at(0), at(1), at(2));
            if (turned == 0.0) {
                if (!flattened) {
                    return std::nullopt;
                }
                continue;
            }
            const int winds = turned > 0.0 ? 1 : -1;
            if (found != 0 && found != winds) {
                return std::nullopt;
            }
            found = winds;
        }
    }
    return found == 0 ? std::nullopt : std::optional<int>(found);
}

/**
 **/
Checked Sheet::markable(const BRep& mesh) {
    const Layer* const layer = mesh.attributes().find(FIXED);
    if (layer != nullptr && (layer->domain != Domain::Edge || layer->type != Type::Bool)) {
        return refuse(std::format("its attribute {} is not a Bool on edges", FIXED));
    }
    return {};
}

/**
 **/
Checked Sheet::readFaces(std::map<Index, Index>* next) {
    for (Index face = 0; face < mesh_->faceCount(); ++face) {
        const std::vector<Index> loop = faceLoop(*mesh_, face);
        if (loop.empty()) {
            return refuse(std::format("face {} has no edge", face));
        }
        Index from = mesh_->edge(loop.back())->vertex();
        for (const Index half : loop) {
            const HalfEdge& edge = *mesh_->edge(half);
            const Index to = edge.vertex();
            there_[to] = 1;
            if (corners_[to] == INVALID_ID) {
                corners_[to] = half;
            }
            edges_.emplace(ordered(from, to), edge.fullEdge());
            if (edge.pair() == INVALID_ID && !next->emplace(from, to).second) {
                return refuse(std::format("its outlines pass through point {} twice", from));
            }
            from = to;
        }
    }
    return {};
}

/**
 **/
Checked Sheet::oneValueEach() const {
    for (const Layer& layer : mesh_->attributes().layers()) {
        if (layer.domain != Domain::Corner) {
            continue;
        }
        for (Index half = 0; half < mesh_->edgeCount(); ++half) {
            const Index vertex = mesh_->edge(half)->vertex();
            if (mesh_->edge(half)->face() == INVALID_ID || corners_[vertex] == INVALID_ID) {
                continue;
            }
            const bool same = std::visit([&](const auto& values) { return values[half] == values[corners_[vertex]]; }, layer.values);
            if (!same) {
                return refuse(layer.type == Type::Uv ? std::format("point {} has several UVs", vertex)
                    : std::format("point {} has several values of {}", vertex, layer.name));
            }
        }
    }
    return {};
}

/**
 **/
Checked Sheet::readOutlines(std::map<Index, Index> next) {
    while (!next.empty()) {
        std::vector<Index>& outline = outlines_.emplace_back();
        double area = 0.0;
        const Index first = next.begin()->first;
        Index point = first;
        do {
            const auto side = next.find(point);
            if (side == next.end()) {
                return refuse(std::format("its outline does not close at point {}", point));
            }
            outline.push_back(point);
            area += turn(glm::dvec2(points_[first]), glm::dvec2(points_[point]), glm::dvec2(points_[side->second]));
            point = side->second;
            next.erase(side);
        } while (point != first);
        // a face's loop runs the other way from its triangles, and so does an outline round faces
        holes_.push_back(area * facing_ > 0.0 ? 1 : 0);
    }
    return {};
}

/**
 **/
void Sheet::readFixed() {
    const std::vector<bool>* const marks = mesh_->attributes().values<bool>(FIXED);
    if (marks == nullptr) {
        return;
    }
    for (const auto& [ends, edge] : edges_) {
        if ((*marks)[edge]) {
            fixed_.push_back({ ends.first, ends.second });
        }
    }
}

/**
 **/
Checked Sheet::has(Index point) const {
    if (point >= mesh_->vertexCount()) {
        return refuse(std::format("it has no point {}", point));
    }
    if (corners_[point] == INVALID_ID) {
        return refuse(std::format("point {} is in no face", point));
    }
    return {};
}

/**
 **/
std::optional<Index> Sheet::edgeBetween(Index first, Index second) const {
    const auto found = edges_.find(ordered(first, second));
    return found == edges_.end() ? std::nullopt : std::optional<Index>(found->second);
}

/**
 **/
Index Sheet::add(const glm::vec2& place, const std::vector<Attributes::Weight>& from) {
    points_.push_back(place);
    there_.push_back(1);
    blends_.push_back(from);
    return static_cast<Index>(points_.size() - 1);
}

/**
 **/
Index Sheet::addOn(const std::array<Index, 2>& ends, float share) {
    const Index point = add(glm::mix(points_[ends[0]], points_[ends[1]], share),
        { { .part = ends[0], .weight = 1.0F - share }, { .part = ends[1], .weight = share } });
    const std::pair<Index, Index> edge = ordered(ends[0], ends[1]);
    for (std::vector<Index>& outline : outlines_) {
        for (std::size_t at = 0; at < outline.size(); ++at) {
            if (ordered(outline[at], outline[(at + 1) % outline.size()]) == edge) {
                outline.insert(outline.begin() + static_cast<std::ptrdiff_t>(at + 1), point);
                break;
            }
        }
    }
    const auto fixed = std::ranges::find_if(fixed_, [&edge](const std::array<Index, 2>& each) { return ordered(each[0], each[1]) == edge; });
    if (fixed != fixed_.end()) {
        *fixed = { ends[0], point };
        fixed_.push_back({ point, ends[1] });
    }
    return point;
}

/**
 **/
void Sheet::move(Index point, const glm::vec2& to) {
    points_[point] = to;
}

/**
 **/
std::size_t Sheet::remove(Index point) {
    there_[point] = 0;
    for (std::size_t at = outlines_.size(); at-- > 0;) {
        std::erase(outlines_[at], point);
        if (outlines_[at].empty()) {
            outlines_.erase(outlines_.begin() + static_cast<std::ptrdiff_t>(at));
            holes_.erase(holes_.begin() + static_cast<std::ptrdiff_t>(at));
        }
    }
    return std::erase_if(fixed_, [point](const std::array<Index, 2>& edge) { return edge[0] == point || edge[1] == point; });
}

/**
 **/
void Sheet::fix(const std::array<Index, 2>& ends) {
    fixed_.push_back(ends);
}

/**
 **/
std::vector<Index> Sheet::standing() const {
    std::vector<Index> standing;
    for (Index point = 0; point < there_.size(); ++point) {
        if (there_[point] != 0) {
            standing.push_back(point);
        }
    }
    return standing;
}

/**
 **/
std::expected<Cut, v3d::type::Failure> Sheet::cut() const {
    Shape shape;
    shape.names = standing();
    std::vector<Index> places(points_.size(), INVALID_ID);
    for (const Index point : shape.names) {
        places[point] = static_cast<Index>(shape.points.size());
        shape.points.push_back(points_[point]);
    }
    shape.outlines = outlines_;
    for (std::vector<Index>& outline : shape.outlines) {
        for (Index& point : outline) {
            point = places[point];
        }
    }
    for (const std::array<Index, 2>& edge : fixed_) {
        shape.edges.push_back({ places[edge[0]], places[edge[1]] });
    }
    std::expected<Cut, v3d::type::Failure> made = flat::cut(shape);
    if (made) {
        // the outlines are known not to cross only once they are cut
        if (const Checked inside = nested(); !inside) {
            return std::unexpected(inside.error());
        }
    }
    return made;
}

/**
 **/
bool Sheet::within(const glm::vec2& place, const std::vector<Index>& outline) const {
    bool inside = false;
    glm::vec2 from = points_[outline.back()];
    for (const Index point : outline) {
        const glm::vec2 to = points_[point];
        // the side is crossed by the line that runs from the place along x
        if ((from.y > place.y) != (to.y > place.y)) {
            const double side = turn(glm::dvec2(from), glm::dvec2(to), glm::dvec2(place));
            inside = inside != (to.y > from.y ? side > 0.0 : side < 0.0);
        }
        from = to;
    }
    return inside;
}

/**
 **/
bool Sheet::covers(const glm::vec2& place) const {
    bool inside = false;
    for (const std::vector<Index>& outline : outlines_) {
        glm::vec2 from = points_[outline.back()];
        for (const Index point : outline) {
            const glm::vec2 to = points_[point];
            const bool beside = glm::clamp(place, glm::min(from, to), glm::max(from, to)) == place;
            if (beside && turn(glm::dvec2(from), glm::dvec2(to), glm::dvec2(place)) == 0.0) {
                return true;
            }
            from = to;
        }
        inside = inside != within(place, outline);
    }
    return inside;
}

/**
 **/
Checked Sheet::nested() const {
    for (std::size_t each = 0; each < outlines_.size(); ++each) {
        const Index first = outlines_[each].front();
        bool hole = false;
        for (std::size_t other = 0; other < outlines_.size(); ++other) {
            hole = hole != (other != each && within(points_[first], outlines_[other]));
        }
        if (hole != (holes_[each] != 0)) {
            return refuse(std::format("{} through point {} would be {}", hole ? "the outline" : "the hole", first, hole ? "inside another" : "outside the mesh"));
        }
    }
    return {};
}

/**
 **/
void Sheet::carryPoints(Attributes* attributes, const std::vector<Index>& standing) const {
    std::vector<Attributes::Blend> blends;
    for (std::size_t added = 0; added < blends_.size(); ++added) {
        attributes->grow(Domain::Point);
        blends.push_back({ .into = static_cast<Index>(mesh_->vertexCount() + added), .from = blends_[added] });
    }
    attributes->blend(Domain::Point, blends);
    attributes->select(Domain::Point, standing);
}

/**
 **/
void Sheet::carryCorners(Attributes* attributes, const BRep& built, const std::vector<Index>& standing) const {
    std::vector<Attributes::Blend> blends;
    for (std::size_t added = 0; added < blends_.size(); ++added) {
        attributes->grow(Domain::Corner);
        Attributes::Blend& blend = blends.emplace_back();
        blend.into = static_cast<Index>(mesh_->edgeCount() + added);
        for (const Attributes::Weight& from : blends_[added]) {
            blend.from.push_back({ .part = corners_[from.part], .weight = from.weight });
        }
    }
    attributes->blend(Domain::Corner, blends);
    std::vector<Index> chosen;
    chosen.reserve(built.edgeCount());
    for (Index half = 0; half < built.edgeCount(); ++half) {
        const Index point = standing[built.edge(half)->vertex()];
        chosen.push_back(point < corners_.size() ? corners_[point] : static_cast<Index>(mesh_->edgeCount() + point - corners_.size()));
    }
    attributes->select(Domain::Corner, chosen);
}

/**
 **/
void Sheet::carryEdges(Attributes* attributes, const BRep& built, const std::vector<Index>& standing) const {
    // one more value, the type's zero, is what an edge that is new takes
    attributes->grow(Domain::Edge);
    std::vector<Index> chosen(built.fullEdgeCount(), static_cast<Index>(mesh_->fullEdgeCount()));
    for (Index face = 0; face < built.faceCount(); ++face) {
        const std::vector<Index> loop = faceLoop(built, face);
        Index from = built.edge(loop.back())->vertex();
        for (const Index half : loop) {
            const Index to = built.edge(half)->vertex();
            if (const std::optional<Index> had = edgeBetween(standing[from], standing[to])) {
                chosen[built.edge(half)->fullEdge()] = *had;
            }
            from = to;
        }
    }
    attributes->select(Domain::Edge, chosen);
}

/**
 **/
void Sheet::carryFaces(Attributes* attributes, const BRep& built, const std::vector<Index>& standing) const {
    const bool any = std::ranges::any_of(attributes->layers(), [](const Layer& layer) { return layer.domain == Domain::Face; });
    if (!any) {
        return;
    }
    const Surface surface(*mesh_);
    std::vector<Index> chosen;
    for (Index face = 0; face < built.faceCount(); ++face) {
        const std::vector<Index> loop = faceLoop(built, face);
        glm::vec3 sum(0.0F);
        for (const Index half : loop) {
            // a point that has moved counts where it was, as the faces of the old mesh do
            const Index point = standing[built.edge(half)->vertex()];
            sum += point < mesh_->vertexCount() ? mesh_->vertex(point)->point() : glm::vec3(points_[point], 0.0F);
        }
        chosen.push_back(surface.faceNearest(sum / static_cast<float>(loop.size())));
    }
    attributes->select(Domain::Face, chosen);
}

/**
 **/
std::expected<Recut, v3d::type::Failure> Sheet::rebuild(BRep* mesh, const Cut& made) const {
    build::Polygons polygons;
    for (const glm::vec2& point : made.points) {
        polygons.points.emplace_back(point, 0.0F);
    }
    for (const std::array<Index, 3>& triangle : made.triangles) {
        polygons.counts.push_back(static_cast<std::uint32_t>(triangle.size()));
        polygons.indices.insert(polygons.indices.end(), triangle.begin(), triangle.end());
    }
    build::Options options;
    options.winding = facing_ > 0 ? build::Winding::CounterClockwise : build::Winding::Clockwise;
    options.weld = false;
    const std::expected<build::Built, v3d::type::Failure> built = build::mesh(polygons, options);
    if (!built) {
        return refuse(built.error().reason);
    }

    const std::vector<Index> standing = this->standing();
    BRep::Snapshot parts = built->mesh->snapshot();
    parts.attributes = mesh->attributes();
    parts.slots = mesh->slots();
    parts.groups = mesh->groups();
    carryPoints(&parts.attributes, standing);
    carryCorners(&parts.attributes, *built->mesh, standing);
    carryEdges(&parts.attributes, *built->mesh, standing);
    carryFaces(&parts.attributes, *built->mesh, standing);
    if (!made.edges.empty() || parts.attributes.find(FIXED) != nullptr) {
        if (const auto added = parts.attributes.add(FIXED, Domain::Edge, Type::Bool, parts.fullEdges); !added) {
            return refuse(added.error().reason);
        }
        std::vector<bool>& marks = *parts.attributes.values<bool>(FIXED);
        std::ranges::fill(marks, false);
        std::set<std::pair<Index, Index>> fixed;
        for (const std::array<Index, 2>& edge : made.edges) {
            fixed.insert(ordered(edge[0], edge[1]));
        }
        for (Index half = 0; half < parts.edges.size(); ++half) {
            // a triangle has three corners, so the half edge before one is the second after it
            const Index before = parts.edges[parts.edges[half].next()].next();
            if (fixed.contains(ordered(parts.edges[before].vertex(), parts.edges[half].vertex()))) {
                marks[parts.edges[half].fullEdge()] = true;
            }
        }
    }

    Recut result{ .cut = true, .points = std::vector<Index>(mesh->vertexCount(), INVALID_ID), .added = {}, .released = 0 };
    for (Index place = 0; place < standing.size(); ++place) {
        if (standing[place] < result.points.size()) {
            result.points[standing[place]] = place;
        } else {
            result.added.push_back(place);
        }
    }
    mesh->restore(parts);
    return result;
}

};  // namespace v3d::brep::flat::internal
