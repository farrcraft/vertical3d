/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Fold.h"

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Pose.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>  // NOLINT(build/include_order)

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Dropped.h"
#include "Node.h"

namespace v3d::asset::media::internal {

namespace {

using v3d::animation::Channel;
using Joint = v3d::animation::Pose::Joint;

/**
 * How many times a second folded keys are sampled between the file's own.
 **/
constexpr double RATE = 60.0;

/**
 * The most samples taken between the file's keys, so a file with a key years away stays small.
 **/
constexpr double MOST_SAMPLES = 65536.0;

/**
 * How far a matrix may be from a turn and a scale, as a share of its size, and be read as one.
 **/
constexpr double ROUNDING = 1e-5;

/**
 * The longest column of a matrix.
 **/
double sizeOf(const glm::dmat3& matrix) {
    return std::max({ glm::length(matrix[0]), glm::length(matrix[1]), glm::length(matrix[2]) });
}

bool alike(const glm::dmat3& one, const glm::dmat3& other) {
    return sizeOf(one - other) <= ROUNDING * std::max(sizeOf(one), sizeOf(other));
}

glm::dmat3 scaled(const glm::dquat& turn, const glm::dvec3& scale) {
    return glm::mat3_cast(turn) * glm::dmat3(glm::dvec3(scale.x, 0.0, 0.0), glm::dvec3(0.0, scale.y, 0.0), glm::dvec3(0.0, 0.0, scale.z));
}

glm::dmat4 matrixOf(const Joint& joint) {
    glm::dmat4 matrix(scaled(glm::normalize(glm::dquat(joint.rotation)), glm::dvec3(joint.scale)));
    matrix[3] = glm::dvec4(glm::dvec3(joint.translation), 1.0);
    return matrix;
}

glm::dmat4 localOf(const cgltf_node& node) {
    glm::mat4 local(1.0F);
    cgltf_node_transform_local(&node, glm::value_ptr(local));
    return glm::dmat4(local);
}

/**
 * The turn nearest to a matrix, by taking the mean of it and its inverse transpose until the two
 * agree. A mirroring is taken as a turn of the matrix negated.
 *
 * @return none for a matrix that is flat, which has no inverse
 **/
std::optional<glm::dquat> turnOf(const glm::dmat3& matrix) {
    constexpr int STEPS = 64;  // a few are enough, and this bounds a matrix that never settles
    constexpr double SETTLED = 1e-14;
    constexpr double FLAT = 1e-12;
    const double size = sizeOf(matrix);
    if (!std::isfinite(size) || size <= 0.0) {
        return std::nullopt;
    }
    glm::dmat3 turn = matrix / size;
    const double volume = glm::determinant(turn);
    if (std::abs(volume) <= FLAT) {
        return std::nullopt;
    }
    if (volume < 0.0) {
        turn = -turn;
    }
    for (int step = 0; step < STEPS; step++) {
        const glm::dmat3 next = (turn + glm::transpose(glm::inverse(turn))) * 0.5;
        const double moved = sizeOf(next - turn);
        turn = next;
        if (moved <= SETTLED) {
            break;
        }
    }
    return glm::normalize(glm::quat_cast(turn));
}

/**
 * A place as a joint holds it, with the nearest turn and without any shear.
 *
 * @param turned the turn of a place that is flat
 **/
Joint folded(const glm::dmat4& matrix, const glm::dquat& turned, Dropped* dropped) {
    const glm::dmat3 shape(matrix);
    const glm::dquat turn = turnOf(shape).value_or(turned);
    const glm::dmat3 stretch = glm::transpose(glm::mat3_cast(turn)) * shape;
    const glm::dvec3 scale(stretch[0][0], stretch[1][1], stretch[2][2]);
    dropped->shear = dropped->shear || !alike(scaled(turn, scale), shape);
    return { .translation = glm::vec3(matrix[3]), .rotation = glm::quat(turn), .scale = glm::vec3(scale) };
}

/**
 * A place that scales every axis alike, or none for one that does not. What is under such a place
 * has no shear from it.
 **/
std::optional<Joint> evenly(const glm::dmat4& matrix) {
    const glm::dmat3 shape(matrix);
    const std::optional<glm::dquat> turn = turnOf(shape);
    if (!turn) {
        return std::nullopt;
    }
    const double scale = (glm::transpose(glm::mat3_cast(*turn)) * shape)[0][0];
    if (!alike(scaled(*turn, glm::dvec3(scale)), shape)) {
        return std::nullopt;
    }
    return Joint{ .translation = glm::vec3(matrix[3]), .rotation = glm::quat(*turn), .scale = glm::vec3(static_cast<float>(scale)) };
}

/**
 * A joint under a place that scales evenly, measured from what that place is measured from.
 **/
Joint under(const Joint& above, const Joint& local) {
    return { .translation = above.translation + (above.rotation * (above.scale * local.translation)),
        .rotation = glm::normalize(above.rotation * local.rotation),
        .scale = above.scale * local.scale };
}

/**
 * Take a joint's keys to where a place that scales evenly puts them. The joint is then where the
 * file has it between the keys too. A tangent is turned and scaled, and not moved.
 **/
void place(const Joint& above, Channel* channel) {
    const bool spline = channel->interpolation == Channel::Interpolation::CubicSpline;
    for (std::size_t index = 0; index < channel->values.size(); index++) {
        glm::vec4& value = channel->values[index];
        if (channel->path == Channel::Path::Rotation) {
            const glm::quat turn = above.rotation * glm::quat(value.w, value.x, value.y, value.z);
            value = glm::vec4(turn.x, turn.y, turn.z, turn.w);
        } else if (channel->path == Channel::Path::Scale) {
            value *= glm::vec4(above.scale, 1.0F);
        } else {
            const bool tangent = spline && index % 3 != 1;
            value = glm::vec4((above.rotation * (above.scale * glm::vec3(value))) + (tangent ? glm::vec3(0.0F) : above.translation), 0.0F);
        }
    }
}

/**
 * The times to sample channels at: every key, and at least RATE times a second between them.
 * Before each key of a stepped channel is a time as near it as can be, so the step stays one.
 **/
std::vector<float> timesOf(const std::vector<Channel>& channels) {
    std::vector<float> keys;
    for (const Channel& channel : channels) {
        for (const float time : channel.times) {
            if (!std::isfinite(time)) {
                continue;
            }
            keys.push_back(time);
            if (channel.interpolation == Channel::Interpolation::Step && time > channel.times.front()) {
                keys.push_back(std::nextafter(time, std::numeric_limits<float>::lowest()));
            }
        }
    }
    std::ranges::sort(keys);
    keys.erase(std::ranges::unique(keys).begin(), keys.end());
    if (keys.empty()) {
        return keys;
    }
    const double length = static_cast<double>(keys.back()) - static_cast<double>(keys.front());
    const double rate = length * RATE > MOST_SAMPLES ? MOST_SAMPLES / length : RATE;
    std::vector<float> times{ keys.front() };
    for (std::size_t key = 1; key < keys.size(); key++) {
        const double start = keys[key - 1];
        const double span = static_cast<double>(keys[key]) - start;
        // a span of a whole number of samples is not given one more by rounding
        const int steps = static_cast<int>(std::ceil((span * rate) - ROUNDING));  // checked: at most MOST_SAMPLES
        for (int step = 1; step < steps; step++) {
            const auto time = static_cast<float>(start + (span * step / steps));
            if (time > times.back() && time < keys[key]) {
                times.push_back(time);
            }
        }
        times.push_back(keys[key]);
    }
    return times;
}

/**
 * A node, every node above it, and null for the scene above them all.
 **/
std::set<const cgltf_node*> lineOf(const cgltf_node* node) {
    std::set<const cgltf_node*> line{ nullptr };
    for (const cgltf_node* at = node; at != nullptr; at = at->parent) {
        line.insert(at);
    }
    return line;
}

};  // namespace

Fold::Fold(const cgltf_node& joint, const cgltf_node* parent, const cgltf_node* root) : joint_(joint) {
    // a joint with no parent is measured from the root, so its nodes end at the first that is
    // the root or above it
    const std::set<const cgltf_node*> ends = lineOf(parent != nullptr ? parent : root);
    const cgltf_node* at = joint.parent;
    while (!ends.contains(at)) {
        between_.insert(between_.begin(), at);
        at = at->parent;
    }
    plain_ = between_.empty();
    if (parent == nullptr && at != root) {
        const glm::dmat4 origin(worldOf(*root));
        // a root scaled to nothing has no inverse, and nothing under it shows
        if (glm::determinant(origin) != 0.0) {
            from_ = glm::inverse(origin) * (at != nullptr ? glm::dmat4(worldOf(*at)) : glm::dmat4(1.0));
            plain_ = false;
        }
    }
    above_ = from_;
    for (const cgltf_node* node : between_) {
        above_ *= localOf(*node);
    }
}

const std::vector<const cgltf_node*>& Fold::between() const noexcept {
    return between_;
}

v3d::animation::Pose::Joint Fold::rest(Dropped* dropped) const {
    const Joint own = restOf(joint_);
    if (plain_) {
        return own;
    }
    if (const std::optional<Joint> even = evenly(above_)) {
        return under(*even, own);
    }
    return folded(above_ * localOf(joint_), glm::normalize(glm::dquat(own.rotation)), dropped);
}

std::vector<v3d::animation::Channel> Fold::channels(const Moves& moves, Dropped* dropped) const {
    const bool keyed = std::ranges::any_of(between_, [&moves](const cgltf_node* node) { return moves.contains(node); });
    const Moves::const_iterator own = moves.find(&joint_);
    if (!keyed && own == moves.end()) {
        return {};
    }
    const std::optional<Joint> even = evenly(above_);
    if (keyed || (!plain_ && !even)) {
        return sampled(moves, dropped);
    }
    std::vector<Channel> read;
    read.reserve(own->second.size());
    for (const cgltf_animation_channel* channel : own->second) {
        read.push_back(readChannel(*channel));
        if (!plain_) {
            place(*even, &read.back());
        }
    }
    return read;
}

std::vector<v3d::animation::Channel> Fold::sampled(const Moves& moves, Dropped* dropped) const {
    std::vector<const cgltf_node*> nodes = between_;
    nodes.push_back(&joint_);
    // the nodes are posed as the joints of a clip of their own
    v3d::animation::Clip clip;
    v3d::animation::Pose pose;
    std::vector<bool> keyed(nodes.size(), false);
    for (std::size_t index = 0; index < nodes.size(); index++) {
        pose.joints.push_back(restOf(*nodes[index]));
        const Moves::const_iterator found = moves.find(nodes[index]);
        if (found == moves.end()) {
            continue;
        }
        keyed[index] = true;
        for (const cgltf_animation_channel* channel : found->second) {
            clip.channels.push_back(readChannel(*channel));
            clip.channels.back().joint = static_cast<std::uint16_t>(index);
        }
    }
    const std::vector<float> times = timesOf(clip.channels);
    if (times.empty()) {
        return {};
    }

    Channel translation{ .path = Channel::Path::Translation, .times = times };
    Channel rotation{ .path = Channel::Path::Rotation, .times = times };
    Channel scale{ .path = Channel::Path::Scale, .times = times };
    const glm::dquat start = turnOf(glm::dmat3(from_)).value_or(glm::identity<glm::dquat>());
    for (const float time : times) {
        v3d::animation::sample(clip, time, &pose);
        glm::dmat4 matrix = from_;
        glm::dquat turned = start;
        for (std::size_t index = 0; index < nodes.size(); index++) {
            matrix *= keyed[index] ? matrixOf(pose.joints[index]) : localOf(*nodes[index]);
            turned = glm::normalize(turned * glm::dquat(pose.joints[index].rotation));
        }
        const Joint made = folded(matrix, turned, dropped);
        translation.values.emplace_back(made.translation, 0.0F);
        rotation.values.emplace_back(made.rotation.x, made.rotation.y, made.rotation.z, made.rotation.w);
        scale.values.emplace_back(made.scale, 0.0F);
    }
    return { translation, rotation, scale };
}

};  // namespace v3d::asset::media::internal
