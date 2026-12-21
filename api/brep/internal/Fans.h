/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <cstddef>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Smoothing.h"

namespace v3d::brep::internal {

/**
 * A face's unit normal. A face whose stored normal is zero, as an extrude's ring is until it is
 * moved, takes one from its points. When those have no area either, it is +z.
 *
 * @return the face's unit normal
 **/
glm::vec3 faceNormal(const BRep& mesh, Index face);

/**
 * The fans of a mesh and the normal each derives.
 *
 * A fan is the corners round one vertex that the surface joins smoothly. It runs from a corner
 * of a smooth face across each edge that has a pair, is not sharp, and has a smooth face beyond.
 * It goes as far as it can either way. A corner of a flat face is a fan of its own. Each fan's
 * corners share one derived normal, the sum of their faces' normals each weighted by the
 * face's angle at the vertex. Where the angles are all zero the sum is unweighted, and where
 * the sum cancels each corner takes its own face's normal.
 *
 * Each fan also gives the space a custom normal is held in. Its axes are the derived normal,
 * the first edge of the fan turned into the plane across it, and a third at right angles to
 * both, toward the way the fan turns. A custom normal is two numbers in that space. The first
 * is its tilt from the derived normal over the mean angle between that normal and the fan's
 * edges, negative for a tilt beyond that mean. The second is its turn about the derived normal
 * from the first edge, over the angle the fan's edges span, negative for a turn beyond the last
 * edge. A first number of 0 is the derived normal itself. Since both are relative to the fan,
 * a custom normal follows the mesh as its points move.
 **/
class Fans final {
 public:
    explicit Fans(const BRep& mesh);

    /**
     * @return the normal a corner is lit by when it holds no custom normal
     **/
    glm::vec3 derived(Index corner) const;

    /**
     * @return the normal a custom normal held as two numbers stands for at a corner, or the
     *         derived normal when its first number is 0 or the fan has no space to hold one
     **/
    glm::vec3 decode(Index corner, const glm::vec2& held) const;

    /**
     * @return a unit normal at a corner as the two numbers that hold it, or zeros when it is
     *         the derived normal or the fan has no space to hold one
     **/
    glm::vec2 encode(Index corner, const glm::vec3& normal) const;

 private:
    /**
     * One fan: its derived normal, and the axes and angles of its space. A space whose alpha
     * or beta is 0 cannot hold a custom normal, as when the fan's first edge lies along the
     * derived normal.
     **/
    struct Fan {
        glm::vec3 normal{0.0F};
        bool cancels = false;
        glm::vec3 reference{0.0F};
        glm::vec3 across{0.0F};
        float alpha = 0.0F;
        float beta = 0.0F;
    };

    /**
     * Find the fan a corner is in and add it, marking each of its corners.
     **/
    void addFan(Index corner);

    /**
     * Find the corners of the fan a corner is in, in the order the fan turns.
     *
     * @return whether the fan goes right round its vertex
     **/
    bool cornersOf(Index corner, std::vector<Index>* corners) const;

    /**
     * Give a fan the axes and angles of its space, from the unit vectors along its edges in the
     * order the fan turns. A closed fan's first edge is also its last.
     **/
    static void space(Fan* fan, const std::vector<glm::vec3>& edges, bool closed);

    /**
     * @return the corner beyond a corner's arriving edge, or INVALID_ID when the fan stops there
     **/
    Index arriving(Index corner) const;

    /**
     * @return the corner beyond a corner's leaving edge, or INVALID_ID when the fan stops there
     **/
    Index leaving(Index corner) const;

    /**
     * @return the unit vector from a corner's vertex along its arriving edge, or along its
     *         leaving edge
     **/
    glm::vec3 inward(Index corner) const;
    glm::vec3 outward(Index corner) const;

    const BRep* mesh_;
    Smoothing smoothing_;
    std::vector<Index> before_;
    std::vector<Fan> fans_;
    std::vector<std::size_t> fanOf_;
};

};  // namespace v3d::brep::internal
