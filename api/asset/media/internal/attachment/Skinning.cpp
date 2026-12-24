/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skinning.h"

#include <api/animation/rig/attachment/Vertices.h>
#include <api/asset/media/internal/RigFields.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <glm/gtc/type_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::asset::media::internal::attachment {

namespace {

/**
 * Below this, a joint is taken to be scaled to nothing.
 **/
constexpr float NO_SIZE = 1e-12F;

/**
 * Add a share to a point's influences, which hold each joint once.
 **/
void add(std::uint16_t joint, float share, std::vector<Skinning::Points::Influence>* influences) {
    const auto same = std::find_if(influences->begin(), influences->end(), [joint](const auto& known) { return known.joint == joint; });
    if (same != influences->end()) {
        same->weight += share;
    } else {
        influences->push_back({ .joint = joint, .weight = share });
    }
}

};  // namespace

Skinning::Skinning(const cgltf_data& data, const std::map<const cgltf_node*, std::uint16_t>& joints, const std::vector<glm::mat4>& placed,
    const std::vector<glm::mat3>& setup) :
    data_(data),
    joints_(joints),
    placed_(placed),
    setup_(setup) {
}

Skinning::Weights Skinning::weightsAt(const Source& source, std::size_t point) {
    Weights found;
    cgltf_accessor_read_uint(source.joints, point, found.joints.data(), found.joints.size());
    cgltf_accessor_read_float(source.weights, point, found.shares.data(), found.shares.size());
    return found;
}

Skinning::Read Skinning::skinned(Points points, const cgltf_skin& skin, const Source& source, const std::string& what) const {
    const std::size_t count = points.positions.size();
    if (source.joints->count != count || source.weights->count != count) {
        return v3d::type::fail(what + "'s mesh has a different number of weights and points");
    }
    // the skin's joints that weight a point, by their index in the rig
    std::map<std::uint16_t, std::size_t> used;
    points.influences.resize(count);
    for (std::size_t point = 0; point < count; point++) {
        const Weights weights = weightsAt(source, point);
        float total = 0.0F;
        for (std::size_t influence = 0; influence < weights.joints.size(); influence++) {
            const cgltf_uint which = weights.joints[influence];
            const float share = weights.shares[influence];
            if (share <= 0.0F) {
                continue;
            }
            if (which >= skin.joints_count) {
                return v3d::type::fail(what + " is weighted to a joint its skin does not hold");
            }
            const auto joint = joints_.find(skin.joints[which]);
            if (joint == joints_.end()) {
                return v3d::type::fail(what + " is weighted to " + called(data_, *skin.joints[which]) + ", which is not one of the rig's joints");
            }
            if (skin.inverse_bind_matrices != nullptr && which >= skin.inverse_bind_matrices->count) {
                return v3d::type::fail(what + "'s skin has no inverse bind matrix for each joint");
            }
            used.emplace(joint->second, which);
            add(joint->second, share, &points.influences[point]);
            total += share;
        }
        if (total <= 0.0F) {
            return v3d::type::fail(what + " has a point no joint weights");
        }
        for (Points::Influence& influence : points.influences[point]) {
            influence.weight /= total;
        }
    }
    for (const auto& [joint, index] : used) {
        points.binds.push_back(bindOf(joint, skin.inverse_bind_matrices, index));
    }
    return points;
}

Skinning::Read Skinning::listed(Points points, const Source& source, bool bound, const std::string& what) const {
    const std::size_t count = points.positions.size();
    if (source.joints == nullptr || source.weights == nullptr || source.joints->type != cgltf_type_vec4 || source.weights->type != cgltf_type_vec4 ||
        source.joints->count != count || source.weights->count != count) {
        return v3d::type::fail(what + "'s joints and weights do not give four of each to every vertex");
    }
    if (bound && (source.binds == nullptr || source.binds->type != cgltf_type_mat4 || source.binds->component_type != cgltf_component_type_r_32f ||
        source.binds->count < setup_.size())) {
        return v3d::type::fail(what + "'s inverseBindMatrices do not give a matrix of floats to each of the rig's joints");
    }
    std::set<std::uint16_t> used;
    points.influences.resize(count);
    for (std::size_t point = 0; point < count; point++) {
        const Weights weights = weightsAt(source, point);
        for (std::size_t influence = 0; influence < weights.joints.size(); influence++) {
            if (weights.shares[influence] <= 0.0F) {
                continue;
            }
            if (weights.joints[influence] >= setup_.size()) {
                return v3d::type::fail(what + "'s joints name a joint the rig does not hold");
            }
            const auto joint = static_cast<std::uint16_t>(weights.joints[influence]);
            used.insert(joint);
            points.influences[point].push_back({ .joint = joint, .weight = weights.shares[influence] });
        }
    }
    if (bound) {
        for (const std::uint16_t joint : used) {
            points.binds.push_back(bindOf(joint, source.binds, joint));
        }
    }
    return points;
}

glm::mat3 Skinning::flat(const glm::mat4& matrix) {
    return glm::mat3(glm::vec3(matrix[0].x, matrix[0].y, 0.0F), glm::vec3(matrix[1].x, matrix[1].y, 0.0F), glm::vec3(matrix[3].x, matrix[3].y, 1.0F));
}

Skinning::Points::Bind Skinning::bindOf(std::uint16_t joint, const cgltf_accessor* matrices, std::size_t index) const {
    glm::mat4 inverse(1.0F);
    if (matrices != nullptr) {
        cgltf_accessor_read_float(matrices, index, glm::value_ptr(inverse), 16);
    }
    // glTF skins the points by the joint's node, and the rig's joint may stand apart from it by its
    // shear and what it inherits. The bind takes up the difference, so that at the setup pose the
    // points stand where glTF puts them. A joint set up at no size cannot take it up
    if (std::abs(glm::determinant(setup_[joint])) <= NO_SIZE) {
        return { .joint = joint, .matrix = flat(inverse) };
    }
    return { .joint = joint, .matrix = glm::inverse(setup_[joint]) * flat(placed_[joint] * inverse) };
}

};  // namespace v3d::asset::media::internal::attachment
