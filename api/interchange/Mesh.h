/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/Crease.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/mesh/PointCrease.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/mesh/Target.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange {

/**
 * A polygon mesh in its node's space: a list of points, and each face as a run of indices into
 * it. counts holds how many corners each face has, and indices holds every face's corners one
 * face after another. A face runs counter-clockwise seen from outside.
 *
 * An attribute holds one value for each part of its domain. A reader leaves out, with a note,
 * an attribute that does not. normals point out of the surface, as the file gives them, and a
 * mesh without them is lit flat. Each UV set has v running up from the bottom left. Each colour
 * is linear red, green, blue and alpha. The first UV set and the first colour are the ones the
 * format makes primary: glTF's TEXCOORD_0 and COLOR_0, and USD's st and displayColor. others
 * holds every other attribute, each under its own name, which is unique among them.
 *
 * slots holds the materials the mesh's faces take. faceSlots holds each face's index in slots, or
 * NO_SLOT for a face that takes none, and is empty when the mesh has no slot.
 *
 * points is the mesh at rest, as it is with no target's weight applied. A mesh deforms by its
 * targets, whose weights the nodes that hold it have, or by its pointKeys, and not by both. A
 * writer notes a mesh that has both. pointKeys holds where every point is at each of some times,
 * rising. The points run straight from one key to the next, and hold the first key's places before
 * it and the last key's after it.
 *
 * influences holds the joints that move each point, one list for each point, of any length. It is
 * empty when no skin moves the mesh. The joints are those of the skin of the node that holds the
 * mesh, and a point whose list is empty stays with that node.
 **/
struct Mesh {
    static constexpr std::int32_t NO_SLOT = -1;

    std::string name;
    std::vector<glm::vec3> points;
    std::vector<std::uint32_t> counts;
    std::vector<std::uint32_t> indices;
    /**
     * Whether the format stores triangles only, so that a quad the author made arrives cut in
     * two.
     **/
    bool triangulated = false;
    std::optional<mesh::Attribute<glm::vec3>> normals;
    std::vector<mesh::Attribute<glm::vec2>> uvs;
    std::vector<mesh::Attribute<glm::vec4>> colors;
    std::vector<mesh::AnyAttribute> others;
    std::vector<mesh::Crease> creases;
    std::vector<mesh::PointCrease> pointCreases;
    std::vector<mesh::Slot> slots;
    std::vector<std::int32_t> faceSlots;
    std::vector<mesh::Target> targets {};
    std::vector<mesh::PointKey> pointKeys {};
    std::vector<mesh::Influences> influences {};
};

};  // namespace v3d::interchange
