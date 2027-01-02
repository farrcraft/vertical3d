/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <scripts/portable/metal/trace/Hit.h>
#include <scripts/portable/metal/trace/Ray.h>

#include <cstdint>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::trial {

/** One case of the trace, as host data, and what a search of everything on the CPU finds in it. **/
struct Scene {
    /** The mesh's vertices at each key time, and its triangles. More than one key is motion. **/
    std::vector<std::vector<glm::vec3>> keys;
    std::vector<glm::uvec3> triangles;

    /** Spheres, as a centre and a radius each. They stand for shapes moya intersects itself. **/
    std::vector<glm::vec4> spheres;

    /** Whether half of each triangle is cut away, in a pattern of its weights. **/
    bool cut { false };

    /** The transforms of the instances of the mesh, at the shutter's start and at its end. **/
    std::vector<glm::mat4> innerStart;
    std::vector<glm::mat4> innerEnd;

    /** The transforms of the instances of that group of instances, where the levels nest. **/
    std::vector<glm::mat4> outer;

    std::vector<Ray> rays;

    /** Every case's name, in the order they run. **/
    static std::vector<std::string> names();

    static Scene make(const std::string & name);

    /** The nearest hit of one ray, by moya's own triangle test. **/
    Hit nearest(const Ray & ray) const;

 private:
    void meshHit(const Ray & ray, std::uint32_t outerId, std::uint32_t innerId, Hit & hit) const;
    void sphereHit(const Ray & ray, Hit & hit) const;
};

};  // namespace v3d::trial
