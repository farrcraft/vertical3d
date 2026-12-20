/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "BRep.h"
#include "Index.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep {

/**
 * Which normals a mesh's triangles carry: each face's own, so the faces show when lit, one
 * averaged at each vertex, so the surface looks curved, or the ones the mesh's attributes give.
 *
 * Vertex averages the normals of every face round a vertex, each weighted by its angle there.
 * Stored gives each corner the normal cornerNormals() does.
 **/
enum class Normals : std::uint8_t { Face, Vertex, Stored };

/**
 * The normal each corner of a mesh is lit by, indexed by half edge.
 *
 * A corner of a flat face has the face's normal. A corner of a smooth face has the average of
 * the normals of the smooth faces round its vertex, each weighted by its angle there. The
 * average stops at a sharp edge, a flat face or the boundary on either side. A mesh with no
 * flat attribute has every face flat. A corner whose CUSTOM_NORMAL is set has that normal
 * instead, which is held relative to the corners averaged with it, so it turns as they do.
 **/
std::vector<glm::vec3> cornerNormals(const BRep& mesh);

/**
 * A mesh as triangles: a position and a normal per vertex, and three indices per triangle.
 *
 * uvs holds each vertex's texture coordinate from the mesh's first Uv attribute on corners, and
 * colors its colour from the first Color attribute on corners or points. Each is empty when the
 * mesh has no such attribute.
 *
 * A triangle winds counter-clockwise seen from outside, the reverse of a face's loop, because
 * that is the front face a pipeline culls by.
 **/
struct Triangles {
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec2> uvs;
    std::vector<glm::vec4> colors;
    std::vector<std::uint32_t> indices;
};

/**
 * The triangles one face is cut into, as the mesh's vertex indices, each counter-clockwise
 * seen from outside.
 *
 * The face is cut by ear clipping in its own plane, so a concave face is cut into triangles
 * that stay inside it. A face of three corners is one triangle. A face that ear clipping cannot
 * cut, such as one whose points all lie on a line, is fanned from its first corner instead,
 * which covers no area either way. A face of fewer than three corners gives nothing.
 **/
std::vector<std::array<Index, 3>> triangulateFace(const BRep& mesh, Index face);

/**
 * The triangles a polygon is cut into, as positions in its points, each counter-clockwise seen
 * from outside.
 *
 * The points run counter-clockwise seen from outside, so the side they turn about is the
 * outside. The polygon is cut by ear clipping in the plane of its Newell normal, as
 * triangulateFace() cuts a face, and one that ear clipping cannot cut is fanned from its first
 * point. A polygon of fewer than three points gives nothing.
 **/
std::vector<std::array<std::size_t, 3>> triangulatePolygon(std::span<const glm::vec3> points);

/**
 * Every face of a mesh as triangles.
 *
 * Each vertex has one copy for each different set of values its corners carry: a normal, a
 * texture coordinate and a colour. Corners that agree share a copy. Face normals give each face
 * its own copies where its neighbours face another way. Vertex normals give each vertex one copy
 * where its texture coordinates and colours agree. A face whose stored normal is zero, as a ring
 * an extrude makes has until it is moved, takes its normal from its points, and +z when those
 * have no area either.
 **/
Triangles triangulate(const BRep& mesh, Normals normals);

};  // namespace v3d::brep
