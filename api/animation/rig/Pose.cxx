/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pose.h"

#include <api/animation/Channel.h>
#include <api/animation/internal/Segment.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/internal/Images.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <optional>
#include <variant>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig {

namespace {

using Interpolation = Channel::Interpolation;

constexpr float HALF_TURN = glm::half_pi<float>();

/**
 * Below this, a parent's x axis is taken to have no length.
 **/
constexpr float NO_LENGTH = 0.0001F;

/**
 * Below this, a joint's x axis turned by its parent is taken to have no length.
 **/
constexpr float NO_TURNED_LENGTH = 0.00001F;

/**
 * Added to the images a sequence has stepped through, so an image does not show a step late
 * where a time lands on its start.
 **/
constexpr float SEQUENCE_ROUNDING = 0.0001F;

/**
 * The most images a sequence steps through from one key, far past any clip's length.
 **/
constexpr float MOST_SEQUENCE_STEPS = 1e9F;

/**
 * A joint's x and y axes, before it is placed.
 **/
glm::mat2 axes(float rotation, glm::vec2 scale, glm::vec2 shear) {
    const float alongX = rotation + shear.x;
    const float alongY = rotation + HALF_TURN + shear.y;
    return glm::mat2(glm::vec2(std::cos(alongX), std::sin(alongX)) * scale.x, glm::vec2(std::cos(alongY), std::sin(alongY)) * scale.y);
}

glm::mat3 affine(const glm::mat2& linear, glm::vec2 origin) {
    return glm::mat3(glm::vec3(linear[0], 0.0F), glm::vec3(linear[1], 0.0F), glm::vec3(origin, 1.0F));
}

/**
 * The parent's axes with its turn and any mirroring taken out, keeping its scale and shear.
 **/
glm::mat2 unturned(const glm::mat2& parent, float* turn) {
    glm::vec2 xAxis = parent[0];
    glm::vec2 yAxis = parent[1];
    float scale = glm::dot(xAxis, xAxis);
    if (scale > NO_LENGTH) {
        scale = std::abs(glm::determinant(parent)) / scale;
        yAxis = glm::vec2(-xAxis.y, xAxis.x) * scale;
        *turn = std::atan2(xAxis.y, xAxis.x);
    } else {
        // with no x axis to turn by, the turn is read from the y axis, which is then mirrored
        // across y as the x axis's case would leave it
        *turn = HALF_TURN - std::atan2(yAxis.y, yAxis.x);
        xAxis = glm::vec2(0.0F);
        yAxis.x = -yAxis.x;
    }
    return glm::mat2(xAxis, yAxis);
}

/**
 * The joint's x axis turned by the parent and made unit length, and y square to it, mirrored
 * when the parent is and the joint keeps a mirroring.
 **/
glm::mat2 unscaled(const glm::mat2& parent, float rotation, bool keepMirror) {
    glm::vec2 xAxis = parent * glm::vec2(std::cos(rotation), std::sin(rotation));
    const float length = glm::length(xAxis);
    if (length > NO_TURNED_LENGTH) {
        xAxis /= length;
    }
    float scale = glm::length(xAxis);
    if (keepMirror && glm::determinant(parent) < 0.0F) {
        scale = -scale;
    }
    const float turn = HALF_TURN + std::atan2(xAxis.y, xAxis.x);
    return glm::mat2(xAxis, glm::vec2(std::cos(turn), std::sin(turn)) * scale);
}

/**
 * A joint's transform in the rig's space, from its local one and its parent's, taking from the
 * parent what the joint inherits.
 **/
glm::mat3 compose(const Pose::Joint& local, const glm::mat3* parent) {
    const glm::mat2 own = axes(local.rotation, local.scale, local.shear);
    if (parent == nullptr) {
        return affine(own, local.translation);
    }
    const glm::mat2 above(*parent);
    const glm::vec2 origin = glm::vec2((*parent) * glm::vec3(local.translation, 1.0F));
    switch (local.inherit) {
        case Joint::Inherit::Normal:
            return affine(above * own, origin);
        case Joint::Inherit::OnlyTranslation:
            return affine(own, origin);
        case Joint::Inherit::NoRotationOrReflection: {
            float turn = 0.0F;
            const glm::mat2 kept = unturned(above, &turn);
            return affine(kept * axes(local.rotation - turn, local.scale, local.shear), origin);
        }
        case Joint::Inherit::NoScale:
        case Joint::Inherit::NoScaleOrReflection: {
            const glm::mat2 kept = unscaled(above, local.rotation, local.inherit == Joint::Inherit::NoScale);
            return affine(kept * axes(0.0F, local.scale, local.shear), origin);
        }
    }
    return affine(own, origin);
}

std::size_t perKey(Interpolation interpolation) {
    return interpolation == Interpolation::CubicSpline ? 3 : 1;
}

/**
 * The key at or before a time and how far on to the next. Before the first key, after the
 * last, or at a time that is not finite, the span is zero and the key is held.
 **/
v3d::animation::internal::Segment locate(const std::vector<float>& times, float time) {
    if (!std::isfinite(time) || time <= times.front()) {
        return {};
    }
    if (time >= times.back()) {
        return { .key = times.size() - 1, .u = 0.0F, .span = 0.0F };
    }
    const std::size_t key = static_cast<std::size_t>(std::distance(times.begin(), std::upper_bound(times.begin(), times.end(), time))) - 1;
    const float span = times[key + 1] - times[key];
    return { .key = key, .u = span > 0.0F ? (time - times[key]) / span : 0.0F, .span = span };
}

/**
 * Hermite between two values, as glTF's cubic spline defines it: the tangents are scaled by
 * the time between the keys.
 **/
template <typename T>
T hermite(const T& from, const T& out, const T& in, const T& to, const v3d::animation::internal::Segment& segment) {
    const float u = segment.u;
    const float u2 = u * u;
    const float u3 = u2 * u;
    const float fromWeight = (2.0F * u3) - (3.0F * u2) + 1.0F;
    const float outWeight = u3 - (2.0F * u2) + u;
    const float toWeight = (-2.0F * u3) + (3.0F * u2);
    const float inWeight = u3 - u2;
    return (fromWeight * from) + ((outWeight * segment.span) * out) + (toWeight * to) + ((inWeight * segment.span) * in);
}

template <typename T>
bool wellFormed(const Clip::Keys<T>& keys) {
    return !keys.times.empty() && keys.values.size() >= keys.times.size() * perKey(keys.interpolation);
}

template <typename T>
T sampleKeys(const Clip::Keys<T>& keys, float time) {
    const v3d::animation::internal::Segment segment = locate(keys.times, time);
    const std::size_t key = segment.key;
    if (keys.interpolation == Interpolation::CubicSpline) {
        if (segment.span <= 0.0F) {
            return keys.values[(key * 3) + 1];
        }
        return hermite(keys.values[(key * 3) + 1], keys.values[(key * 3) + 2], keys.values[(key + 1) * 3], keys.values[((key + 1) * 3) + 1], segment);
    }
    if (segment.span <= 0.0F || keys.interpolation == Interpolation::Step) {
        return keys.values[key];
    }
    return glm::mix(keys.values[key], keys.values[key + 1], segment.u);
}

/**
 * The index of the key at or before a time, or none for steps without a value for each time.
 **/
template <typename T>
std::optional<std::size_t> stepAt(const Clip::Steps<T>& steps, float time) {
    if (steps.times.empty() || steps.values.size() < steps.times.size()) {
        return std::nullopt;
    }
    return locate(steps.times, time).key;
}

void sampleJoint(const Clip::JointChannel& channel, float time, Pose::Joint* joint) {
    const glm::vec2 value = sampleKeys(channel.keys, time);
    switch (channel.path) {
        case Clip::JointChannel::Path::Translation:
            joint->translation = value;
            break;
        case Clip::JointChannel::Path::Rotation:
            joint->rotation = value.x;
            break;
        case Clip::JointChannel::Path::Scale:
            joint->scale = value;
            break;
        case Clip::JointChannel::Path::Shear:
            joint->shear = value;
            break;
    }
}

void sampleDeform(const Rig& rig, const Clip::DeformChannel& channel, float time, Pose::Slot* slot) {
    const attachment::Mesh* mesh = std::get_if<attachment::Mesh>(&rig.attachments[channel.attachment]);
    if (mesh == nullptr || mesh->targets.empty() || channel.times.empty()) {
        return;
    }
    const std::size_t count = mesh->targets.size();
    const std::size_t per = perKey(channel.interpolation);
    if (channel.weights.size() < channel.times.size() * count * per) {
        return;
    }
    const v3d::animation::internal::Segment segment = locate(channel.times, time);
    const std::size_t key = segment.key;
    // one target's weight in run `which` of a key: the weights, or for a cubic spline the in
    // tangents, the weights or the out tangents
    const auto at = [&](std::size_t of, std::size_t which, std::size_t target) { return channel.weights[(((of * per) + which) * count) + target]; };
    const std::size_t value = per == 3 ? 1 : 0;
    slot->deformed = static_cast<std::int32_t>(channel.attachment);
    slot->deform.resize(count);
    for (std::size_t target = 0; target < count; target++) {
        if (segment.span <= 0.0F || channel.interpolation == Interpolation::Step) {
            slot->deform[target] = at(key, value, target);
        } else if (channel.interpolation == Interpolation::Linear) {
            slot->deform[target] = std::lerp(at(key, 0, target), at(key + 1, 0, target), segment.u);
        } else {
            slot->deform[target] = hermite(at(key, 1, target), at(key, 2, target), at(key + 1, 0, target), at(key + 1, 1, target), segment);
        }
    }
}

/**
 * The image a sequence shows at a time, from the key at or before it.
 **/
std::uint32_t sequenceImage(const Clip::SequenceTrack::Key& key, float since, const attachment::Images& shown) {
    const auto images = static_cast<std::int64_t>(shown.images.size());
    auto index = static_cast<std::int64_t>(key.image);
    if (key.mode != Clip::SequenceTrack::Mode::Hold && key.delay > 0.0F && since > 0.0F) {
        const float steps = std::min((since / key.delay) + SEQUENCE_ROUNDING, MOST_SEQUENCE_STEPS);
        index += static_cast<std::int64_t>(steps);  // checked: steps is positive and held below MOST_SEQUENCE_STEPS, which an int64 holds
    }
    const std::int64_t bounce = (images * 2) - 2;
    switch (key.mode) {
        case Clip::SequenceTrack::Mode::Hold:
            break;
        case Clip::SequenceTrack::Mode::Once:
            index = std::min(images - 1, index);
            break;
        case Clip::SequenceTrack::Mode::Loop:
            index %= images;
            break;
        case Clip::SequenceTrack::Mode::Pingpong:
            index = bounce == 0 ? 0 : index % bounce;
            if (index >= images) {
                index = bounce - index;
            }
            break;
        case Clip::SequenceTrack::Mode::OnceReverse:
            index = std::max<std::int64_t>(images - 1 - index, 0);
            break;
        case Clip::SequenceTrack::Mode::LoopReverse:
            index = images - 1 - (index % images);
            break;
        case Clip::SequenceTrack::Mode::PingpongReverse:
            index = bounce == 0 ? 0 : (index + images - 1) % bounce;
            if (index >= images) {
                index = bounce - index;
            }
            break;
    }
    return static_cast<std::uint32_t>(std::clamp<std::int64_t>(index, 0, images - 1));
}

void sampleSequence(const Rig& rig, const Clip::SequenceTrack& track, float time, Pose::Slot* slot) {
    const attachment::Images* images = internal::imagesOf(rig.attachments[track.attachment]);
    const std::optional<std::size_t> key = stepAt(track.keys, time);
    if (images == nullptr || images->images.empty() || !key) {
        return;
    }
    const float since = std::isfinite(time) ? time - track.keys.times[*key] : 0.0F;
    slot->sequenced = static_cast<std::int32_t>(track.attachment);
    slot->image = sequenceImage(track.keys.values[*key], since, *images);
}

void sampleColour(const Clip::ColourChannel& channel, float time, Pose* pose) {
    if (channel.slot >= pose->slots.size() || !wellFormed(channel.keys)) {
        return;
    }
    const glm::vec4 value = sampleKeys(channel.keys, time);
    if (channel.path == Clip::ColourChannel::Path::Colour) {
        pose->slots[channel.slot].colour = value;
    } else {
        pose->slots[channel.slot].dark = glm::vec3(value);
    }
}

void sampleAttachment(const Rig& rig, const Clip::AttachmentTrack& track, float time, Pose* pose) {
    const std::optional<std::size_t> key = stepAt(track.keys, time);
    if (track.slot >= pose->slots.size() || track.slot >= rig.slots.size() || !key) {
        return;
    }
    const std::int32_t name = track.keys.values[*key];
    if (name >= -1 && name < static_cast<std::int32_t>(rig.slots[track.slot].names.size())) {
        pose->slots[track.slot].attachment = name;
    }
}

/**
 * Whether an order lists every one of count slots once.
 **/
bool permutes(const std::vector<std::uint16_t>& order, std::size_t count) {
    if (order.size() != count) {
        return false;
    }
    std::vector<bool> seen(count, false);
    for (const std::uint16_t slot : order) {
        if (slot >= count || seen[slot]) {
            return false;
        }
        seen[slot] = true;
    }
    return true;
}

/**
 * An angle mixed the short way round.
 **/
float mixAngle(float from, float to, float weight) {
    return from + (std::remainder(to - from, 2.0F * glm::pi<float>()) * weight);
}

};  // namespace

Pose rest(const Rig& rig) {
    Pose pose;
    pose.joints.reserve(rig.joints.size());
    for (const Joint& joint : rig.joints) {
        pose.joints.push_back({ .translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale, .shear = joint.shear, .inherit = joint.inherit });
    }
    pose.slots.reserve(rig.slots.size());
    for (const Slot& slot : rig.slots) {
        Pose::Slot shown;
        shown.attachment = slot.attachment;
        shown.colour = slot.colour;
        shown.dark = slot.dark.value_or(glm::vec3(0.0F));
        pose.slots.push_back(shown);
    }
    pose.order.resize(rig.slots.size());
    std::iota(pose.order.begin(), pose.order.end(), static_cast<std::uint16_t>(0));
    return pose;
}

void sample(const Rig& rig, const Clip& clip, float time, Pose* pose) {
    for (const Clip::JointChannel& channel : clip.joints) {
        if (channel.joint < pose->joints.size() && wellFormed(channel.keys)) {
            sampleJoint(channel, time, &pose->joints[channel.joint]);
        }
    }
    for (const Clip::InheritTrack& track : clip.inherits) {
        const std::optional<std::size_t> key = stepAt(track.keys, time);
        if (track.joint < pose->joints.size() && key) {
            pose->joints[track.joint].inherit = track.keys.values[*key];
        }
    }
    for (const Clip::ColourChannel& channel : clip.colours) {
        sampleColour(channel, time, pose);
    }
    for (const Clip::AttachmentTrack& track : clip.attachments) {
        sampleAttachment(rig, track, time, pose);
    }
    for (const Clip::DeformChannel& channel : clip.deforms) {
        if (channel.slot < pose->slots.size() && channel.attachment < rig.attachments.size()) {
            sampleDeform(rig, channel, time, &pose->slots[channel.slot]);
        }
    }
    for (const Clip::SequenceTrack& track : clip.sequences) {
        if (track.slot < pose->slots.size() && track.attachment < rig.attachments.size()) {
            sampleSequence(rig, track, time, &pose->slots[track.slot]);
        }
    }
    if (const std::optional<std::size_t> key = stepAt(clip.order, time)) {
        const std::vector<std::uint16_t>& order = clip.order.values[*key];
        if (order.empty()) {
            pose->order.resize(pose->slots.size());
            std::iota(pose->order.begin(), pose->order.end(), static_cast<std::uint16_t>(0));
        } else if (permutes(order, pose->slots.size())) {
            pose->order = order;
        }
    }
}

Pose blend(const Pose& from, const Pose& to, float weight) {
    if (from.joints.size() != to.joints.size() || from.slots.size() != to.slots.size() || weight <= 0.0F) {
        return from;
    }
    if (weight >= 1.0F) {
        return to;
    }
    // what cannot be mixed comes from the heavier pose, so start from it
    const bool heavier = weight > 0.5F;
    Pose mixed = heavier ? to : from;
    for (std::size_t index = 0; index < from.joints.size(); index++) {
        const Pose::Joint& was = from.joints[index];
        const Pose::Joint& next = to.joints[index];
        Pose::Joint& joint = mixed.joints[index];
        joint.translation = glm::mix(was.translation, next.translation, weight);
        joint.rotation = mixAngle(was.rotation, next.rotation, weight);
        joint.scale = glm::mix(was.scale, next.scale, weight);
        joint.shear = glm::vec2(mixAngle(was.shear.x, next.shear.x, weight), mixAngle(was.shear.y, next.shear.y, weight));
    }
    for (std::size_t index = 0; index < from.slots.size(); index++) {
        const Pose::Slot& was = from.slots[index];
        const Pose::Slot& next = to.slots[index];
        Pose::Slot& slot = mixed.slots[index];
        slot.colour = glm::mix(was.colour, next.colour, weight);
        slot.dark = glm::mix(was.dark, next.dark, weight);
        if (was.deformed == next.deformed && was.deform.size() == next.deform.size()) {
            for (std::size_t target = 0; target < slot.deform.size(); target++) {
                slot.deform[target] = std::lerp(was.deform[target], next.deform[target], weight);
            }
        }
    }
    return mixed;
}

void world(const Rig& rig, const Pose& pose, std::vector<glm::mat3>* out) {
    out->resize(rig.joints.size());
    // a parent precedes its children, so its matrix is ready by the time a child needs it
    for (std::size_t index = 0; index < rig.joints.size(); index++) {
        const Joint& joint = rig.joints[index];
        const Pose::Joint local = index < pose.joints.size()
            ? pose.joints[index]
            : Pose::Joint{ .translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale, .shear = joint.shear, .inherit = joint.inherit };
        const bool hasParent = joint.parent >= 0 && static_cast<std::size_t>(joint.parent) < index;
        (*out)[index] = compose(local, hasParent ? &(*out)[static_cast<std::size_t>(joint.parent)] : nullptr);
    }
}

};  // namespace v3d::animation::rig
