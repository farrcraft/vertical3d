/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <vector>

#include "BRep.h"
#include "Index.h"
#include "Layer.h"

#include <glm/vec4.hpp>

namespace v3d::brep {

/**
 * Whether an assignment changed the mesh, or why it did not run. A refusal changes nothing.
 **/
using Assigned = std::expected<bool, v3d::type::Failure>;

/**
 * The colour a colour attribute gives the parts it is made for before they are painted: opaque
 * white.
 **/
inline constexpr glm::vec4 UNPAINTED{ 1.0F, 1.0F, 1.0F, 1.0F };

/**
 * The greatest crease sharpness. A crease of it is infinitely sharp.
 **/
inline constexpr float GREATEST_CREASE = 10.0F;

/**
 * Make numbered edges sharp, or smooth. A sharp edge splits the normals of the faces either
 * side of it.
 *
 * The SHARP attribute is made, with every edge smooth, when an edge is made sharp and the mesh
 * has none. Making an edge smooth in a mesh with none changes nothing.
 *
 * @param mesh the mesh to change
 * @param edges numbered edges, as HalfEdge::fullEdge() names them
 * @param sharp whether the edges become sharp
 * @return whether a value changed, or why nothing was: an edge the mesh does not number, or a
 *         SHARP attribute that is not a Bool on edges
 **/
[[nodiscard]] Assigned setSharp(BRep& mesh, const std::vector<Index>& edges, bool sharp);

/**
 * Make faces flat, or smooth. A flat face is lit by its own normal at every corner, and a
 * smooth one by normals shared with the smooth faces around each corner.
 *
 * A mesh with no FLAT attribute has every face flat, so the attribute is made, with every face
 * flat, when a face is made smooth. Making a face flat in a mesh with none changes nothing.
 *
 * @return whether a value changed, or why nothing was: a face the mesh does not hold, or a FLAT
 *         attribute that is not a Bool on faces
 **/
[[nodiscard]] Assigned setFlat(BRep& mesh, const std::vector<Index>& faces, bool flat);

/**
 * Give numbered edges or points a crease sharpness, clamped to 0 to GREATEST_CREASE.
 *
 * Edges keep it in EDGE_CREASE and points in POINT_CREASE. The attribute is made, with every
 * part at 0, when a part is given a sharpness above 0 and the mesh has none. A sharpness of 0 in
 * a mesh with none changes nothing.
 *
 * @param mesh the mesh to change
 * @param domain Edge or Point
 * @param parts numbered edges or vertices
 * @param sharpness the crease, clamped to 0 to GREATEST_CREASE
 * @return whether a value changed, or why nothing was. It refuses a domain other than Edge or
 *         Point, and a sharpness that is not a number. It refuses a part the mesh does not hold,
 *         and an attribute of the name that is not a Float on the domain
 **/
[[nodiscard]] Assigned setCrease(BRep& mesh, Domain domain, const std::vector<Index>& parts, float sharpness);

/**
 * Paint points or faces a colour, in the COLOR attribute.
 *
 * A colour lives on points or on corners. Painting points paints a COLOR on points, or every
 * corner at those points when it is on corners. Painting a face paints its corners, so a COLOR
 * on points moves onto the corners first, each corner taking its point's colour. The attribute
 * keeps its place among the mesh's attributes as it moves. When the mesh has none, it is made
 * on the domain painted, points or corners, with every part UNPAINTED.
 *
 * @param mesh the mesh to change
 * @param domain Point or Face
 * @param parts vertices or faces
 * @param colour a linear red, green, blue and alpha
 * @return whether a value changed, or why nothing was. It refuses a domain other than Point or
 *         Face, and a channel that is negative or not a number. It refuses a part the mesh does
 *         not hold, and a COLOR that is not a Color on points or corners
 **/
[[nodiscard]] Assigned setColor(BRep& mesh, Domain domain, const std::vector<Index>& parts, const glm::vec4& colour);

/**
 * The mean crease sharpness of numbered edges or points, 0 where the mesh has none.
 *
 * @param mesh the mesh to read
 * @param domain Edge or Point
 * @param parts numbered edges or vertices
 * @return the mean, or 0 for no parts, another domain, a part the mesh does not hold or an
 *         attribute that is not a Float on the domain
 **/
float creaseOf(const BRep& mesh, Domain domain, const std::vector<Index>& parts);

/**
 * The mean colour of points or faces, as setColor() would paint them: a point's colour, or the
 * colours of the corners at it, and the colours of a face's corners. A mesh with no COLOR is
 * UNPAINTED.
 *
 * @param mesh the mesh to read
 * @param domain Point or Face
 * @param parts vertices or faces
 * @return the mean, or UNPAINTED for no parts, another domain, a part the mesh does not hold or
 *         a COLOR that is not a Color on points or corners
 **/
glm::vec4 colorOf(const BRep& mesh, Domain domain, const std::vector<Index>& parts);

};  // namespace v3d::brep
