/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Surface.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <expected>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::brep::flat {

/**
 * Which part of its image a flat mesh shows at each place in the plane, and where it shows each
 * part.
 *
 * Past the mesh's sides the image runs on as it does in the nearest triangle. A chart is of the
 * mesh as it was when the chart was made.
 **/
class Chart final {
 public:
    /**
     * @param mesh a mesh whose points are all in the plane z = 0
     * @return the chart, or why there is none: the mesh has no UV on its corners, or no area
     **/
    static std::expected<Chart, v3d::type::Failure> of(const BRep& mesh);

    /**
     * @return the UV the mesh has at a place, from the nearest triangle that has an area
     **/
    glm::vec2 uvAt(const glm::vec2& place) const;

    /**
     * @param uv a place on the image, which the mesh need not show
     * @return where the mesh shows it, from the triangle whose UVs are nearest to it. There is
     *         nothing when no triangle covers any area of the image
     **/
    std::optional<glm::vec2> placeAt(const glm::vec2& uv) const;

 private:
    using Triangle = std::array<glm::vec2, 3>;

    /**
     * One side of the chart: triangles that share no point, in a tree, and which of them have an
     * area.
     **/
    struct Side final {
        std::vector<Triangle> triangles;
        std::vector<bool> open;
        Surface surface;
    };

    /**
     * The triangles of a mesh as they lie in the plane, and as they lie on the image.
     **/
    struct Sides final {
        Side places;
        Side uvs;
    };

    explicit Chart(const Sides& sides);

    static std::expected<Side, v3d::type::Failure> sideOf(const std::vector<Triangle>& triangles);

    static bool open(const Side& side);

    /**
     * Take a point from one side to the other, by the triangle nearest to it on the first.
     **/
    static std::optional<glm::vec2> across(const Side& from, const Side& to, const glm::vec2& point);

    Sides sides_;
};

};  // namespace v3d::brep::flat
