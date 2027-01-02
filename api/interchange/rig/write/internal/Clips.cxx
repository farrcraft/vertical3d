/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Clips.h"

#include <api/animation/Channel.h>
#include <api/animation/Event.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/rig/Events.h>
#include <api/interchange/rig/write/internal/solver/Keyed.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Constraints.h"
#include "Part.h"
#include "Played.h"
#include "Reading.h"
#include "Setup.h"
#include "Track.h"
#include "Turns.h"

namespace v3d::interchange::rig::write::internal {

namespace {

namespace rig = v3d::animation::rig;
using Interpolation = v3d::animation::Channel::Interpolation;

/**
 * Whether keys have rising times and the count of values their interpolation has.
 **/
template <typename T>
bool even(const rig::Clip::Keys<T>& keys) {
    return rising(keys.times) && keys.values.size() == keys.times.size() * perKey(keys.interpolation);
}

template <typename T>
bool even(const rig::Clip::Steps<T>& keys) {
    return rising(keys.times) && keys.values.size() == keys.times.size();
}

/**
 * The pointer to an extension's field on a node.
 **/
std::string onNode(std::size_t node, const std::string& field) {
    return "/nodes/" + std::to_string(node) + "/extensions/" + field;
}

/**
 * How many targets an attachment's own deform keys weigh, or none when no keys of its own bend it.
 **/
std::size_t targetsOf(const rig::Rig& rig, std::uint32_t attachment) {
    if (const auto* const mesh = std::get_if<rig::attachment::Mesh>(&rig.attachments[attachment])) {
        return mesh->targets.size();
    }
    const auto* const linked = std::get_if<rig::attachment::LinkedMesh>(&rig.attachments[attachment]);
    if (linked == nullptr || linked->sourceDeform || linked->source >= rig.attachments.size()) {
        return 0;
    }
    const auto* const source = std::get_if<rig::attachment::Mesh>(&rig.attachments[linked->source]);
    return source != nullptr ? source->targets.size() : 0;
}

/**
 * The keys of a joint's shear, which the joint's extension holds.
 **/
Track sheared(const rig::Clip::JointChannel& channel, std::size_t node) {
    Track track{ .target = { .path = onNode(node, "V3D_rig/shear") }, .interpolation = channel.keys.interpolation, .times = channel.keys.times, .width = 2 };
    for (const glm::vec2& value : channel.keys.values) {
        track.values.insert(track.values.end(), { value.x, value.y });
    }
    return track;
}

/**
 * The keys of a joint's translation or its scale, on its node.
 *
 * @param index the node, by its index
 * @param held the node, which keeps its own depth
 **/
Track placed(const rig::Clip::JointChannel& channel, std::size_t index, const Node& held) {
    const bool moves = channel.path == rig::Clip::JointChannel::Path::Translation;
    const float depth = moves ? held.placement.position.z : held.placement.scale.z;
    Track track{ .target = { .node = index, .path = moves ? "translation" : "scale" }, .interpolation = channel.keys.interpolation, .times = channel.keys.times, .width = 3 };
    for (std::size_t value = 0; value < channel.keys.values.size(); value++) {
        // the depth does not change, so its tangents are nothing
        const bool tangent = channel.keys.interpolation == Interpolation::CubicSpline && value % 3 != 1;
        track.values.insert(track.values.end(), { channel.keys.values[value].x, channel.keys.values[value].y, tangent ? 0.0F : depth });
    }
    return track;
}

};  // namespace

Clips::Clips(const Source& source) : source_(source) {
}

std::string Clips::pointer(const std::string& path) const {
    return "/extensions/V3D_rig/rigs/" + std::to_string(source_.index) + "/" + path;
}

std::string Clips::slotNamed(std::uint16_t slot) const {
    return "the slot " + (slot < source_.rig.slots.size() ? source_.rig.slots[slot].name : std::to_string(slot));
}

Played Clips::played(const rig::Clip& clip, const Constraints& constraints, std::vector<std::string>* notes) const {
    Played made;
    const Reading reading{ .keys = "the clip " + clip.name + "'s keys", .tracks = &made.tracks, .notes = notes };
    joints(clip, reading);
    inherits(clip, reading);
    colours(clip, reading);
    attachments(clip, reading);
    deforms(clip, reading);
    sequences(clip, reading);
    order(clip, reading);
    const solver::Keyed keyed(constraints.listed(), pointer("constraints"));
    keyed.add(clip.constraints, reading);
    made.fields = moments(clip, keyed, reading);
    return made;
}

void Clips::joints(const rig::Clip& clip, const Reading& reading) const {
    using Path = rig::Clip::JointChannel::Path;
    for (const rig::Clip::JointChannel& channel : clip.joints) {
        if (channel.joint >= source_.rig.joints.size()) {
            reading.leaveOut("a joint", "since the rig does not hold it");
            continue;
        }
        const std::string named = "the joint " + source_.rig.joints[channel.joint].name;
        const std::size_t node = source_.setup.nodes[channel.joint];
        if (!even(channel.keys)) {
            reading.leaveOut(named, Reading::UNEVEN);
            continue;
        }
        if (channel.path == Path::Shear) {
            reading.add(sheared(channel, node));
            continue;
        }
        if (!source_.setup.direct[channel.joint]) {
            reading.leaveOut(named, "since a node between it and its parent places it");
            continue;
        }
        if (channel.path != Path::Rotation) {
            reading.add(placed(channel, node, source_.scene.nodes[node]));
            continue;
        }
        const auto endless = [](const glm::vec2& value) { return !std::isfinite(value.x); };
        if (std::ranges::any_of(channel.keys.values, endless)) {
            reading.leaveOut(named, "since an angle of them is not finite");
            continue;
        }
        Turns turns = Turns::of(channel.keys);
        reading.add({ .target = { .node = node, .path = "rotation" }, .interpolation = channel.keys.interpolation, .times = std::move(turns.times),
            .values = std::move(turns.values), .width = 4 });
    }
}

void Clips::inherits(const rig::Clip& clip, const Reading& reading) const {
    for (const rig::Clip::InheritTrack& keyed : clip.inherits) {
        if (keyed.joint >= source_.rig.joints.size() || !even(keyed.keys)) {
            reading.leaveOut("what a joint inherits", Reading::UNEVEN);
            continue;
        }
        Track track = steps({ .path = onNode(source_.setup.nodes[keyed.joint], "V3D_rig/inherit") }, keyed.keys.times, true);
        for (const rig::Joint::Inherit inherit : keyed.keys.values) {
            track.values.push_back(static_cast<float>(inherit));
        }
        reading.add(std::move(track));
    }
}

void Clips::colours(const rig::Clip& clip, const Reading& reading) const {
    for (const rig::Clip::ColourChannel& channel : clip.colours) {
        const bool dark = channel.path == rig::Clip::ColourChannel::Path::Dark;
        if (channel.slot >= source_.rig.slots.size() || !even(channel.keys)) {
            reading.leaveOut("the colour of " + slotNamed(channel.slot), Reading::UNEVEN);
            continue;
        }
        if (dark && !source_.rig.slots[channel.slot].dark) {
            reading.leaveOut("the dark colour of " + slotNamed(channel.slot), "since the slot has none");
            continue;
        }
        Track track{ .target = { .path = pointer("slots/" + std::to_string(channel.slot) + (dark ? "/dark" : "/color")) },
            .interpolation = channel.keys.interpolation, .times = channel.keys.times, .width = dark ? std::size_t{ 3 } : std::size_t{ 4 } };
        for (const glm::vec4& value : channel.keys.values) {
            track.values.insert(track.values.end(), { value.r, value.g, value.b });
            if (!dark) {
                track.values.push_back(value.a);
            }
        }
        reading.add(std::move(track));
    }
}

void Clips::attachments(const rig::Clip& clip, const Reading& reading) const {
    for (std::size_t index = 0; index < clip.attachments.size(); index++) {
        const rig::Clip::AttachmentTrack& track = clip.attachments[index];
        const std::string named = "what " + slotNamed(track.slot) + " shows";
        if (track.slot >= source_.rig.slots.size() || !even(track.keys)) {
            reading.leaveOut(named, Reading::UNEVEN);
            continue;
        }
        const auto rest = clip.attachments.begin() + static_cast<std::ptrdiff_t>(index) + 1;
        const auto same = [&track](const rig::Clip::AttachmentTrack& later) { return later.slot == track.slot; };
        if (std::any_of(rest, clip.attachments.end(), same)) {
            continue;  // the last track of a slot is the one that plays
        }
        if (std::ranges::find(source_.parts, track.slot, &Part::slot) == source_.parts.end()) {
            reading.leaveOut(named, "since no skin gives it an attachment");
            continue;
        }
        attachment(track, reading);
    }
}

void Clips::attachment(const rig::Clip::AttachmentTrack& track, const Reading& reading) const {
    const std::vector<std::string>& names = source_.rig.slots[track.slot].names;
    const auto nameOf = [&names](std::int32_t shown) {
        return shown >= 0 && static_cast<std::size_t>(shown) < names.size() ? std::optional(names[static_cast<std::size_t>(shown)]) : std::nullopt;
    };
    // the first part of each name stands for it, which is the first skin's when that gives it one
    std::set<std::string> wanted;
    if (const std::optional<std::string> rest = nameOf(source_.rig.slots[track.slot].attachment)) {
        wanted.insert(*rest);
    }
    for (const std::int32_t shown : track.keys.values) {
        if (const std::optional<std::string> name = nameOf(shown)) {
            wanted.insert(*name);
        }
    }
    std::set<std::string> keyed;
    const auto add = [&](const Part& part) {
        Track visible = steps({ .path = onNode(part.node, "KHR_node_visibility/visible") }, track.keys.times, true);
        for (const std::int32_t shown : track.keys.values) {
            visible.values.push_back(nameOf(shown) == part.name ? 1.0F : 0.0F);
        }
        reading.add(std::move(visible));
        keyed.insert(part.name);
    };
    for (const Part& part : source_.parts) {
        if (part.slot == track.slot && wanted.contains(part.name) && !keyed.contains(part.name)) {
            add(part);
        }
    }
    if (keyed.empty()) {
        // a slot that shows nothing all along still has a key that says so
        add(*std::ranges::find(source_.parts, track.slot, &Part::slot));
    }
}

std::vector<Part> Clips::bentBy(const rig::Clip::DeformChannel& channel) const {
    std::vector<Part> bent;
    const auto known = std::ranges::find_if(source_.parts,
        [&channel](const Part& each) { return each.attachment == channel.attachment && each.slot == channel.slot; });
    if (known != source_.parts.end()) {
        bent.push_back(*known);
    }
    for (const Part& part : source_.parts) {
        if (!part.alone || part.slot != channel.slot) {
            continue;
        }
        const auto* const linked = std::get_if<rig::attachment::LinkedMesh>(&source_.rig.attachments[part.attachment]);
        if (linked != nullptr && linked->sourceDeform && linked->source == channel.attachment) {
            bent.push_back(part);
        }
    }
    return bent;
}

void Clips::deforms(const rig::Clip& clip, const Reading& reading) const {
    for (const rig::Clip::DeformChannel& channel : clip.deforms) {
        const std::vector<Part> bent = bentBy(channel);
        if (bent.empty()) {
            reading.leaveOut("a mesh of " + slotNamed(channel.slot), "since no skin gives the slot the mesh");
            continue;
        }
        const std::size_t targets = targetsOf(source_.rig, channel.attachment);
        for (const Part& part : bent) {
            if (targets == 0) {
                reading.leaveOut("the mesh " + part.name, "since it has no targets of its own to weight");
                continue;
            }
            if (!rising(channel.times) || channel.weights.size() != channel.times.size() * perKey(channel.interpolation) * targets) {
                reading.leaveOut("the mesh " + part.name, "since they do not weight each of its targets at times that rise from 0");
                continue;
            }
            reading.add({ .target = { .node = part.node, .path = "weights" }, .interpolation = channel.interpolation, .times = channel.times, .values = channel.weights });
        }
    }
}

void Clips::sequences(const rig::Clip& clip, const Reading& reading) const {
    for (const rig::Clip::SequenceTrack& keyed : clip.sequences) {
        const auto part = std::ranges::find_if(source_.parts,
            [&keyed](const Part& each) { return each.attachment == keyed.attachment && each.slot == keyed.slot; });
        if (part == source_.parts.end() || !even(keyed.keys)) {
            reading.leaveOut("a sequence of " + slotNamed(keyed.slot), part == source_.parts.end() ? "since no skin gives the slot the attachment" : Reading::UNEVEN);
            continue;
        }
        const std::string sequence = onNode(part->node, "V3D_rig/sequence/");
        Track mode = steps({ .path = sequence + "mode" }, keyed.keys.times, true);
        Track frame = steps({ .path = sequence + "frame" }, keyed.keys.times, true);
        Track delay = steps({ .path = sequence + "delay" }, keyed.keys.times, false);
        for (const rig::Clip::SequenceTrack::Key& key : keyed.keys.values) {
            mode.values.push_back(static_cast<float>(key.mode));
            frame.values.push_back(static_cast<float>(key.image));
            delay.values.push_back(key.delay);
        }
        for (Track* const track : { &mode, &frame, &delay }) {
            reading.add(std::move(*track));
        }
    }
}

void Clips::order(const rig::Clip& clip, const Reading& reading) const {
    const std::size_t slots = source_.rig.slots.size();
    if (clip.order.times.empty()) {
        return;
    }
    if (slots == 0 || !even(clip.order)) {
        reading.leaveOut("the draw order", Reading::UNEVEN);
        return;
    }
    // each slot's place in the order at each key
    std::vector<std::vector<float>> places(slots);
    for (const std::vector<std::uint16_t>& drawn : clip.order.values) {
        std::vector<std::uint16_t> sorted = drawn;
        std::ranges::sort(sorted);
        bool whole = sorted.size() == slots;
        for (std::size_t slot = 0; whole && slot < slots; slot++) {
            whole = sorted[slot] == slot;
        }
        for (std::size_t place = 0; place < slots; place++) {
            places[whole ? drawn[place] : place].push_back(static_cast<float>(place));
        }
    }
    bool moved = false;
    const auto add = [&](std::size_t slot) {
        Track track = steps({ .path = pointer("slots/" + std::to_string(slot) + "/order") }, clip.order.times, true);
        track.values = places[slot];
        reading.add(std::move(track));
        moved = true;
    };
    for (std::size_t slot = 0; slot < slots; slot++) {
        const auto elsewhere = [slot](float place) { return place != static_cast<float>(slot); };
        if (std::ranges::any_of(places[slot], elsewhere)) {
            add(slot);
        }
    }
    if (!moved) {
        add(0);
    }
}

boost::json::object Clips::moments(const rig::Clip& clip, const solver::Keyed& constraints, const Reading& reading) const {
    boost::json::object fields;
    if (!clip.events.empty() && source_.events) {
        if (const auto valid = v3d::animation::Event::validate(clip.events, source_.rig.events); !valid) {
            reading.leaveOut("events", "since " + valid.error().reason);
        } else {
            writeEventKeys(clip.events, &fields);
        }
    }
    if (boost::json::array resets = constraints.resets(clip.constraints, reading); !resets.empty()) {
        fields["resets"] = std::move(resets);
    }
    return fields;
}

};  // namespace v3d::interchange::rig::write::internal
