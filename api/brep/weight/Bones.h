/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

#include <glm/vec3.hpp>

namespace v3d::brep::weight {

/**
 * One joint as automatic() weighs points by it: the weight group its points go in, and its bones.
 *
 * A joint can have several bones, such as one to each joint beneath it. A point is as far from the
 * joint as from the nearest of them.
 **/
struct Bones {
    /**
     * A straight bone between two places in the mesh's own space. The two may be one place, for a
     * joint that is a point.
     **/
    struct Segment {
        glm::vec3 start{ 0.0F };
        glm::vec3 end{ 0.0F };
    };

    Index group = 0;
    std::vector<Segment> segments;
};

};  // namespace v3d::brep::weight
