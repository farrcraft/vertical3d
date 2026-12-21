/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Attribute.h"
#include "Crease.h"
#include "PointCrease.h"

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
 **/
struct Mesh {
    std::string name;
    std::vector<glm::vec3> points;
    std::vector<std::uint32_t> counts;
    std::vector<std::uint32_t> indices;
    /**
     * Whether the format stores triangles only, so that a quad the author made arrives cut in
     * two.
     **/
    bool triangulated = false;
    std::optional<Attribute<glm::vec3>> normals;
    std::vector<Attribute<glm::vec2>> uvs;
    std::vector<Attribute<glm::vec4>> colors;
    std::vector<AnyAttribute> others;
    std::vector<Crease> creases;
    std::vector<PointCrease> pointCreases;
};

};  // namespace v3d::interchange
