/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>

#include <expected>
#include <vector>

namespace v3d::brep::weight::brush {

/**
 * The points of a mesh matched with the places across a mirror plane, so that a stroke on one side
 * is painted on the other as well.
 *
 * A point is matched with the place on the surface nearest to its reflection, when that is within
 * NEAR of the mesh's longest side. A point whose reflection is farther from the surface has no
 * match, as where the mesh has a part on one side alone.
 **/
class Reflection final {
 public:
    /**
     * How far from the surface a reflection may be, as a part of the mesh's longest side.
     **/
    static constexpr float NEAR = 0.02F;

    /**
     * Match the points of a mesh.
     *
     * @param mesh the mesh in the pose it is the same on both sides in, such as before a skin bends
     *        it
     * @param plane the mirror, in the mesh's own space. Its normal need not be a unit vector
     * @return the matches, or why there are none: the plane has no normal, or the mesh has no face
     **/
    [[nodiscard]] static std::expected<Reflection, v3d::type::Failure> of(const BRep& mesh, const v3d::type::geometry::Plane& plane);

    /**
     * @param shares each vertex's share of a stroke
     * @return each vertex's share of the stroke's mirror image, mixed from the shares of the points
     *         round the place it is matched with
     **/
    std::vector<float> across(const std::vector<float>& shares) const;

 private:
    explicit Reflection(std::vector<std::vector<Attributes::Weight>> matches);

    std::vector<std::vector<Attributes::Weight>> matches_;
};

};  // namespace v3d::brep::weight::brush
