/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::bench::boxes {

/** A scene of triangles, three points to each, within a box that every ray is drawn from. **/
struct Triangles {
    std::string name;
    std::vector<glm::vec3> points;
    glm::vec3 low { -1.0F };
    glm::vec3 high { 1.0F };
};

};  // namespace v3d::moya::bench::boxes
