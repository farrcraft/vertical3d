/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <algorithm>
#include <vector>

#include <boost/json.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::test {

/** Check that the points Blender showed at a frame are those of a mesh. **/
inline void checkRecorded(const boost::json::array& recorded, const std::vector<glm::vec3>& places) {
    std::vector<glm::vec3> shown;
    for (const boost::json::value& each : recorded) {
        const boost::json::array& at = each.as_array();
        shown.emplace_back(at[0].to_number<float>(), at[1].to_number<float>(), at[2].to_number<float>());
    }
    const auto within = [](const std::vector<glm::vec3>& all, const glm::vec3& place) {
        return std::ranges::any_of(all, [&place](const glm::vec3& each) { return glm::length(each - place) < 0.001F; });
    };
    for (const glm::vec3& place : places) {
        BOOST_CHECK_MESSAGE(within(shown, place), "Blender has no point at " << place.x << ", " << place.y << ", " << place.z);
    }
    for (const glm::vec3& place : shown) {
        BOOST_CHECK_MESSAGE(within(places, place), "Blender alone has a point at " << place.x << ", " << place.y << ", " << place.z);
    }
}

};  // namespace v3d::interchange::test
