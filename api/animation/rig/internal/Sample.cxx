/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Sample.h"

#include <api/animation/Channel.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/internal/Keyed.h>
#include <api/animation/internal/Segment.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/Mesh.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <variant>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Images.h"
#include "Reach.h"

namespace v3d::animation::rig::internal {

namespace {

using Interpolation = Channel::Interpolation;
using animation::internal::Segment;
using animation::internal::hermite;
using animation::internal::locate;
using animation::internal::perKey;

/**
 * Added to the images a sequence has stepped through, so an image does not show a step late
 * where a time lands on its start.
 **/
constexpr float SEQUENCE_ROUNDING = 0.0001F;

/**
 * The most images a sequence steps through from one key, far past any clip's length.
 **/
constexpr float MOST_SEQUENCE_STEPS = 1e9F;

template <typename T>
bool wellFormed(const Clip::Keys<T>& keys) {
    return !keys.times.empty() && keys.values.size() >= keys.times.size() * perKey(keys.interpolation);
}

template <typename T>
T sampleKeys(const Clip::Keys<T>& keys, float time) {
    const Segment segment = locate(keys.times, time);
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
    const Segment segment = locate(channel.times, time);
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
    const attachment::Images* images = imagesOf(rig.attachments[track.attachment]);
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

};  // namespace

void sampleJoints(const Clip& clip, float time, Pose* pose) {
    for (const Clip::JointChannel& channel : clip.joints) {
        if (channel.joint < pose->joints.size() && wellFormed(channel.keys)) {
            sampleJoint(channel, time, &pose->joints[channel.joint]);
        }
    }
}

void sampleNumbers(const Rig& rig, const Clip& clip, float time, Pose* pose) {
    sampleJoints(clip, time, pose);
    for (const Clip::ColourChannel& channel : clip.colours) {
        sampleColour(channel, time, pose);
    }
    for (const Clip::DeformChannel& channel : clip.deforms) {
        if (channel.slot < pose->slots.size() && channel.attachment < rig.attachments.size()) {
            sampleDeform(rig, channel, time, &pose->slots[channel.slot]);
        }
    }
    animation::internal::sampleNumbers(clip.constraints, time, &pose->constraints);
}

void sampleInherits(const Clip& clip, float time, const Reach& reach, Pose* pose) {
    for (const Clip::InheritTrack& track : clip.inherits) {
        const std::optional<std::size_t> key = stepAt(track.keys, time);
        if (track.joint < pose->joints.size() && key && reach.joint(track.joint) > 0.0F) {
            pose->joints[track.joint].inherit = track.keys.values[*key];
        }
    }
}

void sampleSwitches(const Clip& clip, float time, const Reach& reach, Pose* pose) {
    std::vector<animation::constraint::Values> keyed = pose->constraints;
    animation::internal::sampleSwitches(clip.constraints, time, &keyed);
    for (std::size_t index = 0; index < keyed.size(); index++) {
        if (reach.joint(keyed[index].joint) > 0.0F) {
            pose->constraints[index].switches = keyed[index].switches;
        }
    }
}

void sampleShown(const Rig& rig, const Clip& clip, float time, const Reach& reach, Pose* pose) {
    for (const Clip::AttachmentTrack& track : clip.attachments) {
        if (reach.slot(rig, track.slot) > 0.0F) {
            sampleAttachment(rig, track, time, pose);
        }
    }
    for (const Clip::SequenceTrack& track : clip.sequences) {
        if (track.slot < pose->slots.size() && track.attachment < rig.attachments.size() && reach.slot(rig, track.slot) > 0.0F) {
            sampleSequence(rig, track, time, &pose->slots[track.slot]);
        }
    }
}

void sampleOrder(const Clip& clip, float time, Pose* pose) {
    const std::optional<std::size_t> key = stepAt(clip.order, time);
    if (!key) {
        return;
    }
    const std::vector<std::uint16_t>& order = clip.order.values[*key];
    if (order.empty()) {
        pose->order.resize(pose->slots.size());
        std::iota(pose->order.begin(), pose->order.end(), static_cast<std::uint16_t>(0));
    } else if (permutes(order, pose->slots.size())) {
        pose->order = order;
    }
}

};  // namespace v3d::animation::rig::internal
