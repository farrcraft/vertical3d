/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigAnimation.h"

#include <api/animation/Channel.h>
#include <api/animation/Event.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/interchange/rig/Events.h>
#include <api/interchange/rig/Extension.h>
#include <api/interchange/rig/internal/RigFile.h>
#include <api/interchange/rig/internal/Sampled.h>
#include <api/interchange/rig/constraint/Keying.h>
#include <api/type/Checked.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <numbers>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <glm/vec2.hpp>

namespace v3d::interchange::rig::internal {

namespace {

namespace rig = v3d::animation::rig;
using Interpolation = v3d::animation::Channel::Interpolation;

template <typename T>
using Read = std::expected<T, v3d::type::Failure>;

// the parts of a pointer to a slot's field, a node's field and a node's sequence field
constexpr std::size_t SLOT_PARTS = 7;
constexpr std::size_t NODE_PARTS = 5;
constexpr std::size_t SEQUENCE_PARTS = 6;

/**
 * The path a joint's channel keys, for a channel that keys a node's transform.
 **/
rig::Clip::JointChannel::Path pathOf(cgltf_animation_path_type path) {
    if (path == cgltf_animation_path_type_rotation) {
        return rig::Clip::JointChannel::Path::Rotation;
    }
    if (path == cgltf_animation_path_type_translation) {
        return rig::Clip::JointChannel::Path::Translation;
    }
    return rig::Clip::JointChannel::Path::Scale;
}

/**
 * The mesh whose targets an attachment's own deform keys weigh: a mesh, or the source of a linked
 * mesh that does not bend by its source's keys. Null for any other attachment.
 **/
const rig::attachment::Mesh* weighed(const rig::Rig& rig, std::uint32_t attachment) {
    const auto* const linked = std::get_if<rig::attachment::LinkedMesh>(&rig.attachments[attachment]);
    if (linked != nullptr && linked->sourceDeform) {
        return nullptr;
    }
    return std::get_if<rig::attachment::Mesh>(&rig.attachments[linked != nullptr ? linked->source : attachment]);
}

};  // namespace

void RigAnimation::Building::lasts(const Sampled& keys) {
    clip.duration = std::max(clip.duration, keys.times.back());
    keyed = true;
}

std::optional<std::size_t> RigAnimation::ownerOf(const cgltf_animation_channel& channel, const std::vector<std::string>& pointer) const {
    const cgltf_node* node = channel.target_node;
    bool transform = channel.target_path != cgltf_animation_path_type_weights;
    if (!pointer.empty()) {
        if (pointer.size() > 3 && pointer[0] == "extensions" && pointer[1] == "V3D_rig" && pointer[2] == "rigs") {
            const std::optional<std::size_t> rig = pointerIndex(pointer[3]);
            return rig && *rig < file_->rigs.size() ? rig : std::nullopt;
        }
        const std::optional<std::size_t> index = pointer.size() > 2 && pointer[0] == "nodes" ? pointerIndex(pointer[1]) : std::nullopt;
        if (!index || *index >= data_.nodes_count) {
            return std::nullopt;
        }
        node = &data_.nodes[*index];
        transform = pointer[2] == "translation" || pointer[2] == "rotation" || pointer[2] == "scale" ||
            (pointer.size() > 3 && pointer[2] == "extensions" && pointer[3] == "V3D_rig");
    }
    if (const auto attachment = attachmentOf(node)) {
        return attachment->first;
    }
    // a joint's node can hold a mesh of its own, whose weights are not the rig's
    const auto joint = jointOf(node);
    return joint && transform ? std::optional<std::size_t>(joint->first) : std::nullopt;
}

void RigAnimation::note(const std::string& text) {
    file_->notes.push_back({ .text = text, .figure = owner_ });
}

void RigAnimation::leaveOut(const std::string& what) {
    note("the keys of " + what + " are left out, since no rig holds what they key");
}

std::optional<std::pair<std::size_t, std::uint16_t>> RigAnimation::jointOf(const cgltf_node* node) const {
    for (std::size_t rig = 0; rig < file_->nodes.size(); rig++) {
        if (const auto found = file_->nodes[rig].joints.find(node); found != file_->nodes[rig].joints.end()) {
            return std::make_pair(rig, found->second);
        }
    }
    return std::nullopt;
}

std::optional<std::pair<std::size_t, std::uint32_t>> RigAnimation::attachmentOf(const cgltf_node* node) const {
    for (std::size_t rig = 0; rig < file_->nodes.size(); rig++) {
        if (const auto found = file_->nodes[rig].attachments.find(node); found != file_->nodes[rig].attachments.end()) {
            return std::make_pair(rig, found->second);
        }
    }
    return std::nullopt;
}

RigAnimation::Read<void> RigAnimation::channel(const cgltf_animation_channel& channel) {
    if (channel.sampler == nullptr) {
        return {};
    }
    const Read<std::optional<std::string>> keyed = pointerOf(channel);
    if (!keyed) {
        return std::unexpected(keyed.error());
    }
    if (!*keyed && channel.target_node == nullptr) {
        return {};  // glTF has a reader ignore a channel that names no node
    }
    owner_ = ownerOf(channel, *keyed ? pointerParts(**keyed) : std::vector<std::string>());
    if (owner_) {
        file_->nodes[*owner_].channels.insert(&channel);
    }
    switch (channel.target_path) {
        case cgltf_animation_path_type_translation:
        case cgltf_animation_path_type_rotation:
        case cgltf_animation_path_type_scale:
            return jointKeys(channel);
        case cgltf_animation_path_type_weights:
            return weights(channel);
        default:
            break;
    }
    return *keyed ? pointer(channel, **keyed) : Read<void>();
}

RigAnimation::Read<void> RigAnimation::jointKeys(const cgltf_animation_channel& channel) {
    const std::string node = channel.target_node != nullptr && channel.target_node->name != nullptr ? channel.target_node->name : "a node";
    const std::optional<std::pair<std::size_t, std::uint16_t>> joint = jointOf(channel.target_node);
    if (!joint) {
        leaveOut("the transform of " + node);
        return {};
    }
    const auto [rig, index] = *joint;
    const RigNodes& nodes = file_->nodes[rig];
    if (!nodes.keyed[index]) {
        note("the keys of the joint '" + node + "' are left out, since a node between it and its parent places it");
        return {};
    }
    const bool turning = channel.target_path == cgltf_animation_path_type_rotation;
    const Read<Sampled> keys = Sampled::read(*channel.sampler, turning ? 4 : 3, "the joint '" + node + "'");
    if (!keys) {
        return std::unexpected(keys.error());
    }

    rig::Clip::JointChannel track;
    track.joint = index;
    track.path = pathOf(channel.target_path);
    track.keys.interpolation = keys->interpolation;
    track.keys.times = keys->times;
    if (turning) {
        track.keys.values = turns(*keys, nodes.angles[index]);
    } else {
        const std::size_t values = keys->values.size() / keys->width;
        track.keys.values.reserve(values);
        for (std::size_t value = 0; value < values; value++) {
            track.keys.values.emplace_back(keys->values[value * 3], keys->values[(value * 3) + 1]);
        }
    }
    building_[rig].lasts(*keys);
    building_[rig].clip.joints.push_back(std::move(track));
    return {};
}

std::vector<glm::vec2> RigAnimation::turns(const Sampled& keys, float setup) {
    // a turn about z as the angle it is, each key's taken the short way from the one before,
    // as a quaternion's is, so that the angles run on past half a turn
    std::vector<glm::vec2> values;
    const std::size_t perKey = keys.perKey();
    values.reserve(keys.times.size() * perKey);
    float previous = setup;
    for (std::size_t key = 0; key < keys.times.size(); key++) {
        const float* value = keys.value(key);
        const float length = std::hypot(value[2], value[3]);
        const float w = length > 0.0F ? value[3] / length : 1.0F;
        const float z = length > 0.0F ? value[2] / length : 0.0F;
        const float raw = 2.0F * std::atan2(z, w);
        const float angle = previous + std::remainder(raw - previous, 2.0F * std::numbers::pi_v<float>);
        previous = angle;
        if (perKey == 1) {
            values.emplace_back(angle, 0.0F);
            continue;
        }
        // q = (cos(a/2), sin(a/2)) about z, so (dw, dz) = (-sin(a/2), cos(a/2)) da/2
        const auto rate = [&](const float* tangent) {
            return length > 0.0F ? 2.0F * ((w * tangent[2]) - (z * tangent[3])) / length : 0.0F;
        };
        values.emplace_back(rate(&keys.values[(key * 3) * 4]), 0.0F);
        values.emplace_back(angle, 0.0F);
        values.emplace_back(rate(&keys.values[((key * 3) + 2) * 4]), 0.0F);
    }
    return values;
}

RigAnimation::Read<void> RigAnimation::weights(const cgltf_animation_channel& channel) {
    const std::string node = channel.target_node != nullptr && channel.target_node->name != nullptr ? channel.target_node->name : "a node";
    const std::optional<std::pair<std::size_t, std::uint32_t>> found = attachmentOf(channel.target_node);
    const rig::attachment::Mesh* mesh = found ? weighed(file_->rigs[found->first], found->second) : nullptr;
    if (mesh == nullptr) {
        leaveOut("the deform weights of " + node);
        return {};
    }
    if (mesh->targets.empty()) {
        return v3d::type::fail("the deform keys of the mesh '" + node + "' weight targets it does not have");
    }
    const Read<Sampled> keys = Sampled::read(*channel.sampler, 1, "the mesh '" + node + "'", mesh->targets.size());
    if (!keys) {
        return std::unexpected(keys.error());
    }
    const auto [rig, index] = *found;
    rig::Clip::DeformChannel track;
    track.slot = file_->nodes[rig].slotOf[index];
    track.attachment = index;
    track.interpolation = keys->interpolation;
    track.times = keys->times;
    track.weights = keys->values;
    building_[rig].lasts(*keys);
    building_[rig].clip.deforms.push_back(std::move(track));
    return {};
}

RigAnimation::Read<void> RigAnimation::pointer(const cgltf_animation_channel& channel, const std::string& pointer) {
    const std::vector<std::string> parts = pointerParts(pointer);
    if (parts.size() >= 3 && parts[0] == "extensions" && parts[1] == "V3D_rig") {
        if (parts[2] == "constraints") {
            leaveOut(pointer);
            return {};
        }
        return parts.size() > 4 && parts[4] == "constraints" ? constraintPointer(channel, pointer, parts) : slotPointer(channel, pointer, parts);
    }
    if (parts.size() >= 4 && parts[0] == "nodes" && parts[2] == "extensions") {
        return nodePointer(channel, pointer, parts);
    }
    leaveOut(pointer);
    return {};
}

RigAnimation::Read<void> RigAnimation::slotPointer(const cgltf_animation_channel& channel, const std::string& pointer, const std::vector<std::string>& parts) {
    const std::optional<std::size_t> rig = parts.size() == SLOT_PARTS && parts[2] == "rigs" && parts[4] == "slots" ? pointerIndex(parts[3]) : std::nullopt;
    const std::optional<std::size_t> slot = rig ? pointerIndex(parts[5]) : std::nullopt;
    if (!rig || !slot) {
        return v3d::type::fail("the keys of " + pointer + " key nothing V3D_rig holds");
    }
    if (*rig >= file_->rigs.size() || *slot >= file_->rigs[*rig].slots.size()) {
        return v3d::type::fail("the keys of " + pointer + " key a slot the file does not hold");
    }
    const std::string& field = parts[SLOT_PARTS - 1];
    Building& building = building_[*rig];
    const auto index = static_cast<std::uint16_t>(*slot);
    if (field == "color" || field == "dark") {
        const bool colour = field == "color";
        const Read<Sampled> keys = Sampled::read(*channel.sampler, colour ? 4 : 3, pointer);
        if (!keys) {
            return std::unexpected(keys.error());
        }
        rig::Clip::ColourChannel track;
        track.slot = index;
        track.path = colour ? rig::Clip::ColourChannel::Path::Colour : rig::Clip::ColourChannel::Path::Dark;
        track.keys.interpolation = keys->interpolation;
        track.keys.times = keys->times;
        for (std::size_t value = 0; value < keys->values.size() / keys->width; value++) {
            const float* at = &keys->values[value * keys->width];
            track.keys.values.emplace_back(at[0], at[1], at[2], colour ? at[3] : 1.0F);
        }
        building.lasts(*keys);
        building.clip.colours.push_back(std::move(track));
        return {};
    }
    if (field == "order") {
        Read<Sampled> keys = Sampled::readSteps(*channel.sampler, pointer);
        if (!keys) {
            return std::unexpected(keys.error());
        }
        building.lasts(*keys);
        building.orders[index] = std::move(*keys);
        return {};
    }
    return v3d::type::fail("the keys of " + pointer + " key nothing a slot holds");
}

RigAnimation::Read<void> RigAnimation::constraintPointer(const cgltf_animation_channel& channel, const std::string& pointer, const std::vector<std::string>& parts) {
    const std::optional<std::size_t> rig = parts.size() == SLOT_PARTS && parts[2] == "rigs" ? pointerIndex(parts[3]) : std::nullopt;
    if (!rig || *rig >= file_->rigs.size()) {
        return v3d::type::fail("the keys of " + pointer + " key nothing V3D_rig holds");
    }
    Building& building = building_[*rig];
    const Read<float> last = constraint::Keying(file_->nodes[*rig].constraints.kinds).read(*channel.sampler, pointer,
        &building.clip.constraints);
    if (!last) {
        return std::unexpected(last.error());
    }
    building.clip.duration = std::max(building.clip.duration, *last);
    building.keyed = true;
    return {};
}

RigAnimation::Read<void> RigAnimation::nodePointer(const cgltf_animation_channel& channel, const std::string& pointer, const std::vector<std::string>& parts) {
    const std::optional<std::size_t> index = pointerIndex(parts[1]);
    if (!index || *index >= data_.nodes_count) {
        return v3d::type::fail("the keys of " + pointer + " key a node the file does not hold");
    }
    const cgltf_node* node = &data_.nodes[*index];
    if (parts.size() == NODE_PARTS && parts[3] == "KHR_node_visibility" && parts[4] == "visible") {
        return visibility(channel, pointer, node);
    }
    if (parts[3] != "V3D_rig") {
        leaveOut(pointer);
        return {};
    }
    if (parts.size() == NODE_PARTS && parts[4] == "shear") {
        return shear(channel, pointer, node);
    }
    if (parts.size() == NODE_PARTS && parts[4] == "inherit") {
        return inherit(channel, pointer, node);
    }
    static const std::array<std::string_view, 3> SEQUENCE{ "mode", "frame", "delay" };
    if (parts.size() != SEQUENCE_PARTS || parts[4] != "sequence") {
        return v3d::type::fail("the keys of " + pointer + " key nothing V3D_rig holds");
    }
    const auto field = std::find(SEQUENCE.begin(), SEQUENCE.end(), parts[5]);
    if (field == SEQUENCE.end()) {
        return v3d::type::fail("the keys of " + pointer + " key nothing V3D_rig holds");
    }
    const std::optional<std::pair<std::size_t, std::uint32_t>> found = attachmentOf(node);
    if (!found || file_->nodes[found->first].sequences[found->second].empty()) {
        return v3d::type::fail("the keys of " + pointer + " key a node that is not an attachment with a sequence");
    }
    Read<Sampled> keys = Sampled::readSteps(*channel.sampler, pointer);
    if (!keys) {
        return std::unexpected(keys.error());
    }
    Building& building = building_[found->first];
    building.lasts(*keys);
    building.sequences[found->second][static_cast<std::size_t>(field - SEQUENCE.begin())] = std::move(*keys);
    return {};
}

RigAnimation::Read<void> RigAnimation::visibility(const cgltf_animation_channel& channel, const std::string& pointer, const cgltf_node* node) {
    const std::optional<std::pair<std::size_t, std::uint32_t>> found = attachmentOf(node);
    if (!found) {
        leaveOut(pointer);
        return {};
    }
    Read<Sampled> keys = Sampled::readSteps(*channel.sampler, pointer);
    if (!keys) {
        return std::unexpected(keys.error());
    }
    Building& building = building_[found->first];
    building.lasts(*keys);
    building.visible[file_->nodes[found->first].slotOf[found->second]].emplace_back(found->second, std::move(*keys));
    return {};
}

RigAnimation::Read<void> RigAnimation::shear(const cgltf_animation_channel& channel, const std::string& pointer, const cgltf_node* node) {
    const std::optional<std::pair<std::size_t, std::uint16_t>> joint = jointOf(node);
    if (!joint) {
        return v3d::type::fail("the keys of " + pointer + " key a node that is not a joint");
    }
    const Read<Sampled> keys = Sampled::read(*channel.sampler, 2, pointer);
    if (!keys) {
        return std::unexpected(keys.error());
    }
    rig::Clip::JointChannel track;
    track.joint = joint->second;
    track.path = rig::Clip::JointChannel::Path::Shear;
    track.keys.interpolation = keys->interpolation;
    track.keys.times = keys->times;
    track.keys.values.reserve(keys->values.size() / 2);
    for (std::size_t value = 0; value < keys->values.size() / 2; value++) {
        track.keys.values.emplace_back(keys->values[value * 2], keys->values[(value * 2) + 1]);
    }
    Building& building = building_[joint->first];
    building.lasts(*keys);
    building.clip.joints.push_back(std::move(track));
    return {};
}

RigAnimation::Read<void> RigAnimation::inherit(const cgltf_animation_channel& channel, const std::string& pointer, const cgltf_node* node) {
    const std::optional<std::pair<std::size_t, std::uint16_t>> joint = jointOf(node);
    if (!joint) {
        return v3d::type::fail("the keys of " + pointer + " key a node that is not a joint");
    }
    const Read<Sampled> keys = Sampled::readSteps(*channel.sampler, pointer);
    if (!keys) {
        return std::unexpected(keys.error());
    }
    rig::Clip::InheritTrack track;
    track.joint = joint->second;
    track.keys.times = keys->times;
    track.keys.values.reserve(keys->times.size());
    for (std::size_t key = 0; key < keys->times.size(); key++) {
        const float value = *keys->value(key);
        if (value < 0.0F || value > static_cast<float>(rig::Joint::Inherit::NoScaleOrReflection) || value != std::round(value)) {
            return v3d::type::fail("the keys of " + pointer + " hold a value that is not one of the five ways a joint inherits");
        }
        track.keys.values.push_back(static_cast<rig::Joint::Inherit>(value));
    }
    Building& building = building_[joint->first];
    building.lasts(*keys);
    building.clip.inherits.push_back(std::move(track));
    return {};
}

RigAnimation::Read<void> RigAnimation::events(const cgltf_animation& source) {
    Read<EventKeys> keys = readEventKeys(source);
    if (!keys) {
        return std::unexpected(keys.error());
    }
    if (keys->rigs.size() > building_.size()) {
        return v3d::type::fail("it keys the events of a rig the file does not hold");
    }
    for (std::size_t rig = 0; rig < keys->rigs.size(); rig++) {
        std::vector<v3d::animation::Event::Key>& keyed = keys->rigs[rig];
        if (const Read<void> valid = v3d::animation::Event::validate(keyed, file_->rigs[rig].events); !valid) {
            return v3d::type::fail("the rig '" + file_->rigs[rig].name + "': " + valid.error().reason);
        }
        if (keyed.empty()) {
            continue;
        }
        Building& building = building_[rig];
        building.clip.duration = std::max(building.clip.duration, keyed.back().time);
        building.keyed = true;
        building.clip.events = std::move(keyed);
    }
    return {};
}

RigAnimation::Read<void> RigAnimation::resets(const cgltf_animation& source) {
    Read<constraint::Keying::Resets> resets = constraint::Keying::resets(source);
    if (!resets) {
        return std::unexpected(resets.error());
    }
    // events() has refused an animation that keys more rigs than there are
    for (std::size_t rig = 0; rig < std::min(resets->rigs.size(), building_.size()); rig++) {
        std::vector<v3d::animation::constraint::Keys::Reset>& keyed = resets->rigs[rig];
        if (const Read<void> valid = constraint::Keying(file_->nodes[rig].constraints.kinds).check(keyed); !valid) {
            return v3d::type::fail("the rig '" + file_->rigs[rig].name + "': " + valid.error().reason);
        }
        if (keyed.empty()) {
            continue;
        }
        Building& building = building_[rig];
        building.clip.duration = std::max(building.clip.duration, keyed.back().time);
        building.keyed = true;
        building.clip.constraints.resets = std::move(keyed);
    }
    return {};
}

void RigAnimation::attachments(std::size_t rig, Building* building) const {
    const RigNodes& nodes = file_->nodes[rig];
    for (const auto& [slot, keyed] : building->visible) {
        // a slot shows the attachment a key makes visible, and none once the one it shows is
        // hidden, from its attachment at rest
        std::set<float> times;
        for (const auto& [attachment, keys] : keyed) {
            times.insert(keys.times.begin(), keys.times.end());
        }
        rig::Clip::AttachmentTrack track;
        track.slot = slot;
        std::int32_t shown = file_->rigs[rig].slots[slot].attachment;
        for (const float time : times) {
            std::int32_t made = -1;
            bool hidden = false;
            for (const auto& [attachment, keys] : keyed) {
                const auto at = std::find(keys.times.begin(), keys.times.end(), time);
                if (at == keys.times.end()) {
                    continue;
                }
                const bool visible = *keys.value(static_cast<std::size_t>(at - keys.times.begin())) != 0.0F;
                if (visible) {
                    made = nodes.nameOf[attachment];
                } else if (nodes.nameOf[attachment] == shown) {
                    hidden = true;
                }
            }
            if (made >= 0) {
                shown = made;
            } else if (hidden) {
                shown = -1;
            }
            track.keys.times.push_back(time);
            track.keys.values.push_back(shown);
        }
        building->clip.attachments.push_back(std::move(track));
    }
}

RigAnimation::Read<void> RigAnimation::order(std::size_t rig, Building* building) const {
    if (building->orders.empty()) {
        return {};
    }
    // the slots are drawn by rising order, and slots of equal order in the setup order
    std::set<float> times;
    for (const auto& [slot, keys] : building->orders) {
        times.insert(keys.times.begin(), keys.times.end());
    }
    const std::vector<std::int64_t>& rest = file_->nodes[rig].orders;
    for (const float time : times) {
        std::vector<std::int64_t> orders = rest;
        for (const auto& [slot, keys] : building->orders) {
            const std::optional<std::int32_t> order = v3d::type::toInteger(*keys.stepAt(time), WHOLE);
            if (!order) {
                return v3d::type::fail("the order keys of the slot '" + file_->rigs[rig].slots[slot].name + "' hold an order that is not a whole number");
            }
            orders[slot] = *order;
        }
        std::vector<std::uint16_t> drawn(orders.size());
        std::iota(drawn.begin(), drawn.end(), static_cast<std::uint16_t>(0));
        std::stable_sort(drawn.begin(), drawn.end(), [&orders](std::uint16_t left, std::uint16_t right) { return orders[left] < orders[right]; });
        building->clip.order.times.push_back(time);
        building->clip.order.values.push_back(std::move(drawn));
    }
    return {};
}

RigAnimation::Read<void> RigAnimation::sequences(std::size_t rig, Building* building) const {
    const RigNodes& nodes = file_->nodes[rig];
    for (const auto& [attachment, keyed] : building->sequences) {
        // each key takes the mode, frame and delay held at its time, or the sequence's own at rest
        const boost::json::object& rest = nodes.sequences[attachment];
        const auto restOf = [&rest](std::string_view field) {
            const boost::json::value* value = rest.if_contains(field);
            return value != nullptr && value->is_number() ? static_cast<float>(value->to_number<double>()) : 0.0F;
        };
        const std::array<float, 3> fallback{ restOf("mode"), restOf("frame"), restOf("delay") };
        std::set<float> times;
        for (const std::optional<Sampled>& keys : keyed) {
            if (keys) {
                times.insert(keys->times.begin(), keys->times.end());
            }
        }
        rig::Clip::SequenceTrack track;
        track.slot = nodes.slotOf[attachment];
        track.attachment = attachment;
        for (const float time : times) {
            std::array<float, 3> held = fallback;
            for (std::size_t field = 0; field < held.size(); field++) {
                if (const std::optional<Sampled>& keys = keyed[field]) {
                    held[field] = *keys->stepAt(time);
                }
            }
            const std::optional<std::uint32_t> mode = v3d::type::toCount(held[0], static_cast<std::uint32_t>(rig::Clip::SequenceTrack::Mode::PingpongReverse));
            const std::optional<std::uint32_t> frame = v3d::type::toCount(held[1], std::numeric_limits<std::uint32_t>::max());
            if (!mode || !frame) {
                return v3d::type::fail("the sequence keys of the attachment " + std::to_string(attachment) + " hold a mode or a frame out of range");
            }
            track.keys.times.push_back(time);
            track.keys.values.push_back({ .mode = static_cast<rig::Clip::SequenceTrack::Mode>(*mode), .image = *frame, .delay = held[2] });
        }
        building->clip.sequences.push_back(std::move(track));
    }
    return {};
}

RigAnimation::Read<void> RigAnimation::finish(const std::string& name, std::size_t index) {
    for (std::size_t rig = 0; rig < building_.size(); rig++) {
        Building& building = building_[rig];
        if (!building.keyed) {
            continue;
        }
        building.clip.name = name;
        attachments(rig, &building);
        if (const Read<void> done = order(rig, &building); !done) {
            return done;
        }
        if (const Read<void> done = sequences(rig, &building); !done) {
            return done;
        }
        for (auto& slider : file_->nodes[rig].constraints.sliders) {
            if (slider.animation == index) {
                slider.settings.clip = boost::make_shared<const rig::Clip>(building.clip);
            }
        }
        file_->clips[rig].push_back(std::move(building.clip));
    }
    return {};
}

RigAnimation::Read<void> RigAnimation::slide(RigFile* file) {
    for (std::size_t rig = 0; rig < file->rigs.size(); rig++) {
        rig::Rig& holder = file->rigs[rig];
        for (const auto& slider : file->nodes[rig].constraints.sliders) {
            if (!slider.settings.clip) {
                return v3d::type::fail("the rig '" + holder.name + "': the slider '" + slider.settings.name +
                    "' slides through an animation that keys nothing of the rig");
            }
            holder.constraints[slider.constraint] = boost::make_shared<const rig::constraint::Slider>(slider.settings);
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> RigAnimation::read(const cgltf_data& data, RigFile* file) {
    for (cgltf_size index = 0; index < data.animations_count; index++) {
        const cgltf_animation& source = data.animations[index];
        const std::string what = "the animation '" + std::string(source.name != nullptr ? source.name : "") + "': ";
        RigAnimation animation(data, file);
        for (cgltf_size channel = 0; channel < source.channels_count; channel++) {
            if (const Read<void> done = animation.channel(source.channels[channel]); !done) {
                return v3d::type::fail(what + done.error().reason);
            }
        }
        if (const Read<void> done = animation.events(source); !done) {
            return v3d::type::fail(what + done.error().reason);
        }
        if (const Read<void> done = animation.resets(source); !done) {
            return v3d::type::fail(what + done.error().reason);
        }
        if (const Read<void> done = animation.finish(source.name != nullptr ? source.name : "", index); !done) {
            return done;
        }
    }
    return slide(file);
}

};  // namespace v3d::interchange::rig::internal
