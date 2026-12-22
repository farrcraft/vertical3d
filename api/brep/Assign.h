/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <vector>

#include "BRep.h"
#include "Index.h"
#include "Layer.h"

#include <glm/vec3.hpp>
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
 * The number MATERIAL holds for a face in no slot.
 **/
inline constexpr std::int32_t NO_SLOT = -1;

/**
 * Two unit normals whose dot product is at least this are the same normal: they are within
 * about 0.8 degrees of each other.
 **/
inline constexpr float SAME_NORMAL = 1.0F - 1.0e-4F;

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
 * Light every corner of a mesh by a normal given for it, as a file's normals light its mesh.
 *
 * Each face is made flat when every corner's normal is the face's own, and smooth otherwise.
 * Each edge between two smooth faces is made sharp when the normals either side of it differ
 * at either end, and every other edge smooth. A corner whose normal still differs from the one
 * those flags derive is given it in CUSTOM_NORMAL, and every other corner (0, 0). The attribute
 * is made only when a corner needs it, and removed when none does. Two normals are the same
 * when they are within SAME_NORMAL. A normal that is zero or not finite is taken to be whatever
 * the corner derives. cornerNormals() then gives each corner its normal, within SAME_NORMAL,
 * unless the corner's fan has no space to hold one, as when its first edge lies along its
 * derived normal.
 *
 * @param mesh the mesh to change
 * @param normals one for each corner, indexed by half edge
 * @return whether a value changed, or why nothing was: a count of normals other than the
 *         mesh's corners, or a FLAT, SHARP or CUSTOM_NORMAL of another domain or type
 **/
[[nodiscard]] Assigned setNormals(BRep& mesh, const std::vector<glm::vec3>& normals);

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
 * Put faces in a material slot, or in none.
 *
 * The MATERIAL attribute is made, with every other face in no slot, when a face is put in a slot
 * and the mesh has none. Taking a face from its slot in a mesh with none changes nothing.
 *
 * @param mesh the mesh to change
 * @param faces the faces to put in the slot
 * @param slot the slot's place in BRep::slots(), or nothing for no slot
 * @return whether a value changed, or why nothing was: a face or a slot the mesh does not hold,
 *         or a MATERIAL attribute that is not an Int on faces
 **/
[[nodiscard]] Assigned setSlot(BRep& mesh, const std::vector<Index>& faces, const std::optional<Index>& slot);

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
