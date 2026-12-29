/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Binds.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <vector>

#include "Mesh.h"

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat {

/**
 **/
bool placing(const glm::mat3& matrix) {
    for (int column = 0; column < 3; column++) {
        if (!std::isfinite(matrix[column].x) || !std::isfinite(matrix[column].y) || matrix[column].z != (column == 2 ? 1.0F : 0.0F)) {
            return false;
        }
    }
    const float area = glm::determinant(matrix);
    return std::isfinite(area) && area != 0.0F;
}

/**
 **/
glm::mat3 undone(const glm::mat3& matrix) {
    const glm::mat3 made = glm::inverse(matrix);
    return { glm::vec3(glm::vec2(made[0]), 0.0F), glm::vec3(glm::vec2(made[1]), 0.0F), glm::vec3(glm::vec2(made[2]), 1.0F) };
}

/**
 **/
std::expected<void, v3d::type::Failure> checkBinds(const std::vector<Mesh::Bind>& binds, const std::vector<std::string>& groups) {
    std::set<std::string> bound;
    std::set<std::int64_t> joints;
    for (const Mesh::Bind& bind : binds) {
        if (std::ranges::find(groups, bind.group) == groups.end()) {
            return v3d::type::fail("binds the weight group '" + bind.group + "', which it does not have");
        }
        if (!bound.insert(bind.group).second || !joints.insert(bind.joint).second) {
            return v3d::type::fail("binds a weight group or a joint twice");
        }
        if (!placing(bind.matrix)) {
            return v3d::type::fail("binds the weight group '" + bind.group + "' with a matrix that cannot be used");
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::item::flat
