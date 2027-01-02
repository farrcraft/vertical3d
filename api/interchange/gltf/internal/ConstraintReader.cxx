/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ConstraintReader.h"

#include <api/animation/Clip.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Solver.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/constraint/Channels.h>
#include <api/interchange/constraint/Skeleton.h>
#include <api/interchange/rig/constraint/Keying.h>
#include <api/interchange/rig/constraint/SkeletonConstraints.h>
#include <api/interchange/rig/constraint/SkeletonKinds.h>
#include <api/interchange/rig/Extension.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

namespace {

namespace extended = v3d::interchange::rig;
using extended::constraint::Keying;
using extended::constraint::SkeletonConstraints;
using v3d::animation::constraint::Keys;
using v3d::type::Failure;

/**
 * The skin of the first node with a mesh and a skin, a node before those beneath it.
 **/
const cgltf_skin* firstSkin(const std::vector<const cgltf_node*>& roots) {
    std::vector<const cgltf_node*> pending(roots.rbegin(), roots.rend());
    while (!pending.empty()) {
        const cgltf_node* const node = pending.back();
        pending.pop_back();
        if (node->mesh != nullptr && node->skin != nullptr && node->skin->joints_count > 0) {
            return node->skin;
        }
        for (cgltf_size child = node->children_count; child > 0; child--) {
            pending.push_back(node->children[child - 1]);
        }
    }
    return nullptr;
}

/**
 * The parts of the pointer to a field of a model's constraint, or none for a channel that keys
 * anything else.
 **/
std::vector<std::string> partsOf(const std::string& pointer) {
    std::vector<std::string> parts = extended::pointerParts(pointer);
    const bool ours = parts.size() >= 3 && parts[0] == "extensions" && parts[1] == "V3D_rig" && parts[2] == "constraints";
    return ours ? parts : std::vector<std::string>();
}

/**
 * Add the tracks that key what none of those before them does.
 **/
template <typename T>
void addNew(const std::vector<T>& from, std::vector<T>* tracks) {
    const std::vector<T> before = *tracks;
    for (const T& track : from) {
        const auto same = [&track](const T& other) { return other.constraint == track.constraint && other.index == track.index; };
        if (std::ranges::none_of(before, same)) {
            tracks->push_back(track);
        }
    }
}

};  // namespace

ConstraintReader::ConstraintReader(const cgltf_data& data) : data_(data) {
}

std::string ConstraintReader::why(const Failure& failure) const {
    return "the gltf asset " + path_ + " holds constraints that cannot be read: " + failure.reason;
}

std::expected<void, Failure> ConstraintReader::read(const std::string& path, const std::vector<const cgltf_node*>& roots,
    const std::unordered_map<const cgltf_node*, std::size_t>& nodes, const Scene& scene, std::vector<std::string>* notes) {
    path_ = path;
    const std::expected<std::optional<boost::json::object>, Failure> extension = extended::extension(data_.data_extensions, data_.data_extensions_count, "V3D_rig");
    if (!extension) {
        return v3d::type::fail(why(extension.error()));
    }
    const boost::json::object holder = extension->value_or(boost::json::object());
    const boost::json::value* const list = holder.if_contains("constraints");
    if (list == nullptr || (list->is_array() && list->as_array().empty())) {
        return {};
    }
    listed_ = true;
    const cgltf_skin* const skin = firstSkin(roots);
    std::vector<const cgltf_node*> named;
    if (skin != nullptr) {
        named.assign(skin->joints, skin->joints + skin->joints_count);
    }
    for (const cgltf_node* const joint : named) {
        const auto node = nodes.find(joint);
        if (node == nodes.end()) {
            notes->emplace_back("the constraints are left out, since a joint of their skin is outside the scene that is read");
            return {};
        }
        skin_.push_back(node->second);
    }
    std::optional<constraint::Skeleton> skeleton = constraint::skeletonOf(scene.nodes, skin_);
    if (!skeleton) {
        notes->emplace_back("the constraints are left out, since their skin and the nodes above it are more joints than can be numbered");
        return {};
    }
    skeleton_ = std::move(*skeleton);
    std::map<const cgltf_node*, std::uint16_t> joints;
    for (std::size_t joint = 0; joint < named.size(); joint++) {
        joints.emplace(named[joint], *skeleton_.jointOf(skin_[joint]));
    }
    std::expected<SkeletonConstraints::Found, Failure> found = SkeletonConstraints::read(data_, holder, joints, &skeleton_.joints);
    if (!found) {
        return v3d::type::fail(why(found.error()));
    }
    found_ = std::move(*found);
    for (cgltf_size index = 0; index < data_.animations_count; index++) {
        const cgltf_animation& animation = data_.animations[index];
        std::expected<Keys, Failure> keys = keysIn(animation);
        if (!keys) {
            const std::string name = animation.name != nullptr ? animation.name : "";
            Failure broken = keys.error();
            broken.reason = "the animation '" + name + "': " + broken.reason;
            return v3d::type::fail(why(broken));
        }
        keys_.push_back(std::move(*keys));
    }
    noteSpaces(scene, notes);
    return {};
}

std::expected<Keys, Failure> ConstraintReader::keysIn(const cgltf_animation& animation) const {
    // a pointer to a model's constraint is /extensions/V3D_rig/constraints/{}/{}
    constexpr std::size_t PARTS = 5;
    const Keying keying(found_.kinds);
    Keys read;
    for (cgltf_size index = 0; index < animation.channels_count; index++) {
        const cgltf_animation_channel& channel = animation.channels[index];
        const std::expected<std::optional<std::string>, Failure> pointer = extended::pointerOf(channel);
        if (!pointer) {
            return std::unexpected(pointer.error());
        }
        const std::string text = pointer->value_or(std::string());
        const std::vector<std::string> parts = partsOf(text);
        if (channel.sampler == nullptr || parts.empty()) {
            continue;
        }
        if (parts.size() != PARTS) {
            return v3d::type::fail("the keys of " + text + " key nothing V3D_rig holds");
        }
        if (const std::expected<float, Failure> last = keying.read(*channel.sampler, text, &read); !last) {
            return std::unexpected(last.error());
        }
    }
    std::expected<Keying::Resets, Failure> resets = Keying::resets(animation);
    if (!resets) {
        return std::unexpected(resets.error());
    }
    if (const std::expected<void, Failure> valid = keying.check(resets->model); !valid) {
        return std::unexpected(valid.error());
    }
    read.resets = std::move(resets->model);
    return read;
}

void ConstraintReader::noteSpaces(const Scene& scene, std::vector<std::string>* notes) const {
    const std::set<std::size_t> held(skin_.begin(), skin_.end());
    const auto jointAbove = [&scene, &held](std::size_t node) {
        std::optional<std::size_t> at = constraint::above(scene.nodes, node);
        while (at && !held.contains(*at)) {
            at = constraint::above(scene.nodes, *at);
        }
        return at;
    };
    const auto top = std::ranges::find_if(skin_, [&jointAbove](std::size_t node) { return !jointAbove(node); });
    for (const auto& solver : skeleton_.joints.constraints) {
        for (const std::uint16_t joint : extended::constraint::placedLocally(*solver)) {
            const std::size_t node = skeleton_.nodes[joint];
            const std::optional<std::size_t> joined = jointAbove(node);
            const std::optional<std::size_t> from = joined || top == skin_.end() ? joined : constraint::above(scene.nodes, *top);
            if (constraint::above(scene.nodes, node) != from) {
                notes->push_back("the constraint " + solver->constraint().name + " measures the joint " + scene.nodes[node].name +
                    " from the node above it, and a game measures it from a joint further up");
            }
        }
    }
}

bool ConstraintReader::keys(const cgltf_animation_channel& channel) const {
    if (!listed_) {
        return false;
    }
    const std::expected<std::optional<std::string>, Failure> pointer = extended::pointerOf(channel);
    return pointer && *pointer && !partsOf(**pointer).empty();
}

Keys ConstraintReader::keysOf(std::span<const cgltf_animation* const> animations) const {
    Keys played;
    for (const cgltf_animation* const animation : animations) {
        const auto index = static_cast<std::size_t>(animation - data_.animations);
        if (index >= keys_.size()) {
            continue;  // the constraints are left out, or there are none
        }
        const Keys& held = keys_[index];
        addNew(held.numbers, &played.numbers);
        addNew(held.switches, &played.switches);
        if (played.resets.empty()) {
            played.resets = held.resets;
        }
    }
    return played;
}

std::expected<void, Failure> ConstraintReader::finish(const std::map<const cgltf_animation*, std::size_t>& clips, Scene* scene) {
    const std::set<std::size_t> moved = constraint::moved(scene->nodes, skin_);
    std::vector<v3d::animation::Clip> played(keys_.size());
    for (const SkeletonConstraints::Found::Sliding& sliding : found_.sliders) {
        const auto named = clips.find(&data_.animations[sliding.animation]);
        const clip::Clip* const own = named != clips.end() ? &scene->clips[named->second] : nullptr;
        v3d::animation::Clip& clip = played[sliding.animation];
        clip.name = own != nullptr ? own->name : std::string();
        clip.channels = constraint::jointChannels(own != nullptr ? own->channels : scene->channels, skeleton_.nodes, moved);
        clip.duration = constraint::lastKey(clip.channels, own != nullptr ? own->constraintKeys : scene->constraintKeys);
    }
    if (const std::expected<void, Failure> done = SkeletonConstraints::slide(found_, played, &skeleton_.joints); !done) {
        return v3d::type::fail(why(done.error()));
    }
    if (!skeleton_.joints.constraints.empty()) {
        scene->constraints.joints = std::move(skeleton_.nodes);
        scene->constraints.solvers = std::move(skeleton_.joints.constraints);
    }
    return {};
}

};  // namespace v3d::interchange::gltf::internal
