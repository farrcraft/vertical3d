/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Node.h"

#include <api/animation/Channel.h>
#include <api/animation/Pose.h>

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>  // NOLINT(build/include_order)

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::asset::media::internal {

glm::mat4 worldOf(const cgltf_node& node) {
    glm::mat4 world(1.0F);
    cgltf_node_transform_world(&node, glm::value_ptr(world));
    return world;
}

v3d::animation::Pose::Joint restOf(const cgltf_node& node) {
    v3d::animation::Pose::Joint joint;
    if (node.has_matrix != 0) {
        const glm::mat4 local = glm::make_mat4(node.matrix);
        joint.translation = glm::vec3(local[3]);
        joint.scale = glm::vec3(glm::length(glm::vec3(local[0])), glm::length(glm::vec3(local[1])), glm::length(glm::vec3(local[2])));
        if (joint.scale.x == 0.0F || joint.scale.y == 0.0F || joint.scale.z == 0.0F) {
            // an axis of no length shows no turn
            return joint;
        }
        const glm::mat3 turn(glm::vec3(local[0]) / joint.scale.x, glm::vec3(local[1]) / joint.scale.y,
            glm::vec3(local[2]) / joint.scale.z);
        joint.rotation = glm::quat_cast(turn);
        return joint;
    }
    if (node.has_translation != 0) {
        joint.translation = glm::make_vec3(node.translation);
    }
    if (node.has_rotation != 0) {
        // glTF stores x, y, z, w and glm's constructor takes w first
        joint.rotation = glm::quat(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]);
    }
    if (node.has_scale != 0) {
        joint.scale = glm::make_vec3(node.scale);
    }
    return joint;
}

bool moves(const cgltf_animation_channel& channel) {
    return channel.sampler != nullptr && channel.target_node != nullptr &&
        (channel.target_path == cgltf_animation_path_type_translation || channel.target_path == cgltf_animation_path_type_rotation ||
            channel.target_path == cgltf_animation_path_type_scale);
}

v3d::animation::Channel readChannel(const cgltf_animation_channel& source) {
    using v3d::animation::Channel;
    Channel channel;
    if (source.target_path == cgltf_animation_path_type_rotation) {
        channel.path = Channel::Path::Rotation;
    } else if (source.target_path == cgltf_animation_path_type_scale) {
        channel.path = Channel::Path::Scale;
    }

    const cgltf_animation_sampler& sampler = *source.sampler;
    switch (sampler.interpolation) {
        case cgltf_interpolation_type_step:
            channel.interpolation = Channel::Interpolation::Step;
            break;
        case cgltf_interpolation_type_cubic_spline:
            channel.interpolation = Channel::Interpolation::CubicSpline;
            break;
        default:
            channel.interpolation = Channel::Interpolation::Linear;
            break;
    }

    channel.times.resize(sampler.input->count);
    for (cgltf_size key = 0; key < sampler.input->count; ++key) {
        cgltf_accessor_read_float(sampler.input, key, &channel.times[key], 1);
    }
    // a translation or a scale is three floats, and a rotation is four. An integer rotation
    // reads as its normalised value
    const cgltf_size width = channel.path == Channel::Path::Rotation ? 4 : 3;
    channel.values.assign(sampler.output->count, glm::vec4(0.0F));
    for (cgltf_size value = 0; value < sampler.output->count; ++value) {
        cgltf_accessor_read_float(sampler.output, value, glm::value_ptr(channel.values[value]), width);
    }
    return channel;
}

};  // namespace v3d::asset::media::internal
