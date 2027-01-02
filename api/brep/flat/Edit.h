/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <array>
#include <expected>
#include <optional>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>

#include "Move.h"
#include "Recut.h"

/*
 * Each function here edits a flat mesh: one whose points are all in the plane z = 0. The mesh is
 * sound, as BRep::validate() and BRep::validateStrict() have it.
 *
 * The mesh is cut into triangles again, as cut() cuts a shape, when its triangles cannot stay as
 * they are. The shape is the mesh's outlines, its other points and its fixed edges. The new faces
 * face the way the old ones did.
 *
 * What a cut keeps:
 * - A point that stays keeps the value it has in every attribute on points and on corners exactly.
 *   Its weights, its blend shape targets, its held shape and its UV are among them. The points that
 *   stay keep their order, and new ones come after them.
 * - A new point's values are blended from the triangle it is in.
 * - An edge that still joins the same two points keeps its values. Any other has the type's zero.
 * - A new triangle has the values of the face its middle was in.
 * - The mesh keeps its slots and its weight groups.
 * - A vertex that no face uses is left out.
 *
 * Each function refuses, and changes nothing, when:
 * - a point is not in the plane z = 0, or the mesh has no face
 * - the mesh folds over itself, so that some triangles face the other way
 * - a point's corners differ in the value of an attribute, as where a point has several UVs
 * - the attribute FIXED is not a Bool on edges
 * - a point or an edge it is given is not the mesh's
 * - cut() refuses the shape that is wanted. A point the reason names is one of the mesh's vertices.
 *   A new point has the number after the last of them, and the next new one the number after that
 * - a hole would be outside the mesh, or an outline inside another
 */
namespace v3d::brep::flat {

/**
 * The name of the attribute that marks the fixed edges of a flat mesh: those an artist set, which
 * no triangle crosses. It is a Bool on edges. A mesh without it has none.
 **/
inline constexpr std::string_view FIXED = "fixed_edge";

/**
 * Add points inside a mesh.
 *
 * A point placed exactly on an outline or a fixed edge becomes a point of it.
 *
 * @param mesh the mesh to change
 * @param places where the points go
 * @return what was done, or why nothing was. It also refuses a place outside the mesh
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> addPoints(BRep& mesh, const std::vector<glm::vec2>& places);

/**
 * Add a point on an edge of a mesh, which can be on an outline, fixed, or neither.
 *
 * An outline or a fixed edge runs through the new point, however the place is rounded. The
 * point's values are blended from the edge's ends.
 *
 * @param mesh the mesh to change
 * @param ends the vertices the edge joins
 * @param share how far along the edge the point is, from 0 at the first end to 1 at the second,
 *        with neither included
 * @return what was done, or why nothing was. It also refuses two points that no edge joins
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> addPointOnEdge(BRep& mesh, const std::array<Index, 2>& ends, float share);

/**
 * Move points of a mesh.
 *
 * The points keep every value they have, a UV included, so an image on the mesh follows them. The
 * mesh is cut again only when a triangle would turn over or have no area. A mesh whose triangles
 * all turn over together, as where it is mirrored, keeps them and faces the other way.
 *
 * @param mesh the mesh to change
 * @param moves the points and where each goes, no point twice
 * @return what was done, or why nothing was
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> movePoints(BRep& mesh, const std::vector<Move>& moves);

/**
 * Move points of a mesh and leave its image where it is.
 *
 * It does what movePoints() does. Each point that moves then takes the UV the mesh had at its new
 * place, as Chart::uvAt() gives it. The image stays exactly where it was on a mesh that shows it
 * without bending it.
 *
 * @param mesh the mesh to change
 * @param moves the points and where each goes, no point twice
 * @return what was done, or why nothing was. It also refuses a mesh with no UVs
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> slidePoints(BRep& mesh, const std::vector<Move>& moves);

/**
 * Give a mesh other outlines, with none of the points and fixed edges it has.
 *
 * Each new point takes its values from the place on the old mesh that is nearest to it. Its UV is
 * the one Chart::uvAt() gives, so the image stays where it is.
 *
 * @param mesh the mesh to change
 * @param outlines each outline as its points in order. One inside another is a hole
 * @param spacing how far apart the points added inside are, or nothing to add none
 * @return what was done, or why nothing was. Recut::added has the points of the outlines in order,
 *         then those inside
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> replaceOutlines(BRep& mesh, const std::vector<std::vector<glm::vec2>>& outlines,
    std::optional<float> spacing = std::nullopt);

/**
 * Remove points of a mesh.
 *
 * An outline then joins the points either side of the one that went, and one with no point left
 * goes. A fixed edge with an end that goes is released.
 *
 * @param mesh the mesh to change
 * @param points the vertices to remove
 * @return what was done, or why nothing was
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> removePoints(BRep& mesh, const std::vector<Index>& points);

/**
 * Fix edges between points of a mesh, so that no triangle crosses them.
 *
 * A fixed edge that runs through a point is marked in parts. The mesh is cut again only when it
 * does not have one of the edges.
 *
 * @param mesh the mesh to change
 * @param edges the two vertices each edge joins
 * @return what was done, or why nothing was
 **/
[[nodiscard]] std::expected<Recut, v3d::type::Failure> fixEdges(BRep& mesh, const std::vector<std::array<Index, 2>>& edges);

/**
 * Release fixed edges. The mesh keeps its triangles, and those of a later cut can cross where the
 * edges were.
 *
 * @param mesh the mesh to change
 * @param edges numbered edges, as HalfEdge::fullEdge() names them
 * @return whether an edge was released, or why nothing was: an edge the mesh does not number, or a
 *         FIXED attribute that is not a Bool on edges
 **/
[[nodiscard]] Assigned releaseEdges(BRep& mesh, const std::vector<Index>& edges);

};  // namespace v3d::brep::flat
