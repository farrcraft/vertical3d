/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/Influence.h>

#include <cstddef>
#include <optional>
#include <vector>

#include "Kind.h"
#include "Motion.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 * What a skin's joints make of each point of its mesh, in the mesh item's own space.
 **/
class Blended final {
 public:
    /**
     * @param given a skin with a bind
     * @param lists the influences of each point of its geometry, which outlive this
     **/
    Blended(const Kind::Given& given, const std::vector<v3d::brep::weight::Influences>& lists);

    /**
     * Where a point of the mesh goes from a place, or nothing when no joint moves it.
     **/
    std::optional<glm::dvec3> from(std::size_t point, const glm::dvec3& place) const;

 private:
    const std::vector<v3d::brep::weight::Influences>& lists_;
    std::vector<std::optional<glm::dmat4>> matrices_;   // by group, nothing for one that moves no point
    bool linearly_;
    // the space dual quaternions are blended in, which the mesh is stretched into
    glm::dmat3 into_{ 1.0 };
    glm::dmat3 back_{ 1.0 };
    std::vector<std::optional<Motion>> motions_;
};

};  // namespace v3d::editor::scene::deform
