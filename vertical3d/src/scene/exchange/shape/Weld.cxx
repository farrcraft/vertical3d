/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Weld.h"

#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Target.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::shape {

/**
 **/
std::vector<v3d::brep::Index> weld(const interchange::Mesh& source, bool skinned, v3d::brep::build::Polygons* polygons) {
    std::vector<v3d::brep::Index> became(source.points.size(), v3d::brep::INVALID_ID);
    const bool astray = std::ranges::any_of(polygons->indices, [&source](std::uint32_t point) { return point >= source.points.size(); });
    if (astray) {
        // the build refuses the mesh, and says why
        return became;
    }
    const auto together = [&source, skinned](std::uint32_t one, std::uint32_t other) {
        return (!skinned || source.influences[one] == source.influences[other]) &&
            std::ranges::all_of(source.targets, [&source, one, other](const interchange::mesh::Target& target) {
                return target.points.size() != source.points.size() || target.points[one] == target.points[other];
            });
    };
    const auto before = [](const glm::vec3& one, const glm::vec3& other) {
        return std::tie(one.x, one.y, one.z) < std::tie(other.x, other.y, other.z);
    };
    // the first of the mesh's points for each that is kept, by where they are
    std::map<glm::vec3, std::vector<std::uint32_t>, decltype(before)> kept(before);
    std::vector<glm::vec3> points;
    for (std::uint32_t& index : polygons->indices) {
        const std::uint32_t point = index;
        if (became[point] == v3d::brep::INVALID_ID) {
            std::vector<std::uint32_t>& here = kept[source.points[point]];
            const auto same = std::ranges::find_if(here, [&together, point](std::uint32_t each) { return together(each, point); });
            if (same == here.end()) {
                here.push_back(point);
                became[point] = static_cast<v3d::brep::Index>(points.size());
                points.push_back(source.points[point]);
            } else {
                became[point] = became[*same];
            }
        }
        index = became[point];
    }
    polygons->points = std::move(points);
    return became;
}

};  // namespace v3d::editor::scene::exchange::shape
