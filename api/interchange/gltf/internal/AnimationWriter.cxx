/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "AnimationWriter.h"

#include <api/animation/Clip.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Solver.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/constraint/Channels.h>
#include <api/interchange/Light.h>
#include <api/interchange/Node.h>
#include <api/interchange/rig/write/SkeletonConstraints.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

namespace {

std::string_view interpolationOf(Channel::Interpolation interpolation) {
    switch (interpolation) {
        case Channel::Interpolation::Step:
            return "STEP";
        case Channel::Interpolation::CubicSpline:
            return "CUBICSPLINE";
        case Channel::Interpolation::Linear:
            break;
    }
    return "LINEAR";
}

/**
 * The glTF path of a channel of a node's placement.
 **/
std::string_view placementPathOf(Channel::Path path) {
    switch (path) {
        case Channel::Path::Rotation:
            return "rotation";
        case Channel::Path::Scale:
            return "scale";
        default:
            return "translation";
    }
}

/**
 * Whether a channel holds a value for each of its times, and tangents too when it is a spline.
 **/
bool evenKeys(const Channel& channel) {
    const std::size_t count = channel.times.size();
    if (channel.values.size() != count) {
        return false;
    }
    return channel.interpolation != Channel::Interpolation::CubicSpline || (channel.inTangents.size() == count && channel.outTangents.size() == count);
}

};  // namespace

AnimationWriter::AnimationWriter(const Scene& scene, const rig::write::SkeletonConstraints& constraints, const Made& made) :
    scene_(scene),
    constraints_(constraints),
    made_(made),
    moved_(constraint::moved(scene.nodes, made.skins.skeleton())) {
}

std::map<std::size_t, std::size_t> AnimationWriter::run() {
    const std::optional<std::size_t> timeline =
        addAnimation({}, { .channels = scene_.channels, .weightKeys = scene_.weightKeys, .constraintKeys = scene_.constraintKeys });
    std::vector<std::optional<std::size_t>> clips;
    clips.reserve(scene_.clips.size());
    for (const clip::Clip& clip : scene_.clips) {
        clips.push_back(addAnimation(clip.name.empty() ? clip::UNNAMED : clip.name,
            { .channels = clip.channels, .weightKeys = clip.weightKeys, .constraintKeys = clip.constraintKeys }));
    }
    std::map<std::size_t, std::size_t> sliding;
    std::map<const v3d::animation::Clip*, std::size_t> written;
    for (std::size_t index = 0; index < scene_.constraints.solvers.size(); index++) {
        const v3d::animation::Clip* const slid = constraints_.clipOf(index);
        if (slid == nullptr) {
            continue;
        }
        if (const std::optional<std::size_t> played = playedBy(*slid, timeline, clips)) {
            const auto clip = std::ranges::find(clips, played);
            const v3d::animation::constraint::Keys& keys =
                clip == clips.end() ? scene_.constraintKeys : scene_.clips[static_cast<std::size_t>(clip - clips.begin())].constraintKeys;
            noteLength(*scene_.constraints.solvers[index], constraint::lastKey(slid->channels, keys));
            sliding.emplace(index, *played);
            continue;
        }
        if (!written.contains(slid)) {
            const clip::Clip alone{ .name = slid->name.empty() ? "slider" : slid->name,
                .channels = constraint::nodeChannels(slid->channels, scene_.constraints.joints) };
            made_.notes->push_back("the clip " + alone.name + " that a slider alone holds is written as one of the scene's");
            const std::optional<std::size_t> animation =
                addAnimation(alone.name, { .channels = alone.channels, .weightKeys = alone.weightKeys, .constraintKeys = alone.constraintKeys });
            // the constraint is left out when its clip has no channel, so there is an animation
            written.emplace(slid, animation.value_or(0));
        }
        noteLength(*scene_.constraints.solvers[index], constraint::lastKey(slid->channels, {}));
        sliding.emplace(index, written.at(slid));
    }
    return sliding;
}

bool AnimationWriter::same(const v3d::animation::Clip& slid, const std::vector<Channel>& channels) const {
    std::vector<Channel> played;
    for (const Channel& channel : channels) {
        const bool places = channel.path == Channel::Path::Translation || channel.path == Channel::Path::Rotation || channel.path == Channel::Path::Scale;
        if (places && moved_.contains(channel.node) && !channel.times.empty()) {
            played.push_back(channel);
        }
    }
    const std::vector<Channel> own = constraint::nodeChannels(slid.channels, scene_.constraints.joints);
    return std::ranges::is_permutation(played, own);
}

std::optional<std::size_t> AnimationWriter::playedBy(const v3d::animation::Clip& slid, const std::optional<std::size_t>& timeline,
    const std::vector<std::optional<std::size_t>>& clips) {
    if (slid.name.empty()) {
        return timeline && same(slid, scene_.channels) ? timeline : std::nullopt;
    }
    const auto named = std::ranges::find(scene_.clips, slid.name, &clip::Clip::name);
    return named != scene_.clips.end() && same(slid, named->channels) ? clips[static_cast<std::size_t>(named - scene_.clips.begin())] : std::nullopt;
}

void AnimationWriter::noteLength(const v3d::animation::constraint::Solver& constraint, float lasts) {
    constexpr float NEAR = 1.0e-5F;
    const auto* const slider = dynamic_cast<const v3d::animation::constraint::Slider*>(&constraint);
    if (slider == nullptr || !slider->settings().clip || std::abs(slider->settings().clip->duration - lasts) <= NEAR) {
        return;
    }
    const auto& settings = slider->settings();
    if (settings.loop || (settings.source && !settings.timeEnd)) {
        made_.notes->push_back("the clip " + settings.clip->name + " of the constraint " + settings.name + " lasts to its last key, since a file holds no other length");
    }
}

std::vector<AnimationWriter::Pointer> AnimationWriter::pointersOf(const Channel& channel) const {
    const Node& node = scene_.nodes[channel.node];
    if (node.camera && *node.camera < scene_.cameras.size()) {
        std::vector<Pointer> pointers = lensPointersOf(channel.path, scene_.cameras[*node.camera], *node.camera);
        if (!pointers.empty()) {
            return pointers;
        }
    }
    if (node.light && *node.light < scene_.lights.size()) {
        return emissionPointersOf(channel.path, scene_.lights[*node.light], *node.light);
    }
    return {};
}

std::vector<AnimationWriter::Pointer> AnimationWriter::lensPointersOf(Channel::Path path, const Camera& camera, std::size_t index) {
    const bool perspective = camera.projection == Camera::Projection::Perspective;
    const std::string lens = "/cameras/" + std::to_string(index) + (perspective ? "/perspective/" : "/orthographic/");
    switch (path) {
        case Channel::Path::Yfov:
            if (perspective) {
                return { { lens + "yfov", 0, 1, 1.0F } };
            }
            break;
        case Channel::Path::Magnification:
            if (!perspective) {
                return { { lens + "xmag", 0, 1, 1.0F }, { lens + "ymag", 1, 1, 1.0F } };
            }
            break;
        case Channel::Path::Clipping:
            // a perspective camera with no far plane has no zfar to key
            if (perspective && camera.clipping.y <= 0.0F) {
                return { { lens + "znear", 0, 1, 1.0F } };
            }
            return { { lens + "znear", 0, 1, 1.0F }, { lens + "zfar", 1, 1, 1.0F } };
        default:
            break;
    }
    return {};
}

std::vector<AnimationWriter::Pointer> AnimationWriter::emissionPointersOf(Channel::Path path, const Light& light, std::size_t index) {
    const std::string emission = "/extensions/KHR_lights_punctual/lights/" + std::to_string(index) + "/";
    switch (path) {
        case Channel::Path::Colour:
            return { { emission + "color", 0, 3, 1.0F } };
        case Channel::Path::Intensity:
            return { { emission + "intensity", 0, 1, LUMENS_PER_WATT } };
        case Channel::Path::Cone:
            if (light.type == Light::Type::Spot) {
                return { { emission + "spot/outerConeAngle", 0, 1, 1.0F }, { emission + "spot/innerConeAngle", 1, 1, 1.0F } };
            }
            break;
        default:
            break;
    }
    return {};
}

std::size_t AnimationWriter::addSampler(const Channel& channel, std::size_t times, std::size_t first, std::size_t width, float factor,
    boost::json::array* samplers) {
    const bool cubic = channel.interpolation == Channel::Interpolation::CubicSpline;
    std::vector<float> values;
    const auto add = [&values, first, width, factor](const glm::vec4& value) {
        for (std::size_t index = first; index < first + width; index++) {
            values.push_back(value[static_cast<glm::length_t>(index)] * factor);
        }
    };
    for (std::size_t key = 0; key < channel.times.size(); key++) {
        if (cubic) {
            add(channel.inTangents[key]);
        }
        add(channel.values[key]);
        if (cubic) {
            add(channel.outTangents[key]);
        }
    }
    samplers->push_back(boost::json::object{ { "input", times }, { "output", made_.buffer->addFloats(values, width, std::nullopt, false) },
        { "interpolation", interpolationOf(channel.interpolation) } });
    return samplers->size() - 1;
}

void AnimationWriter::addWeightKeys(const std::vector<WeightKeys>& weightKeys, const std::string& where, boost::json::array* samplers, boost::json::array* channels) {
    for (const WeightKeys& keys : weightKeys) {
        const Node* node = keys.node < scene_.nodes.size() ? &scene_.nodes[keys.node] : nullptr;
        const bool held = node != nullptr && node->mesh && *node->mesh < made_.meshes.size() && made_.meshes[*node->mesh];
        const std::size_t targets = held ? scene_.meshes[*node->mesh].targets.size() : 0;
        if (!fits(keys, targets)) {
            made_.notes->push_back("the keyed weights of node " + (node != nullptr ? node->name : std::string()) + where +
                " do not match the targets of a mesh it holds, so they are left out");
            continue;
        }
        std::vector<float> outputs;
        const auto add = [&outputs, targets](const std::vector<float>& weights, std::size_t key) {
            const auto first = weights.begin() + static_cast<std::ptrdiff_t>(key * targets);
            outputs.insert(outputs.end(), first, first + static_cast<std::ptrdiff_t>(targets));
        };
        const bool cubic = keys.interpolation == Channel::Interpolation::CubicSpline;
        for (std::size_t key = 0; key < keys.times.size(); key++) {
            if (cubic) {
                add(keys.inTangents, key);
            }
            add(keys.values, key);
            if (cubic) {
                add(keys.outTangents, key);
            }
        }
        const std::size_t times = made_.buffer->addFloats(keys.times, 1, std::nullopt, true);
        samplers->push_back(boost::json::object{ { "input", times }, { "output", made_.buffer->addFloats(outputs, 1, std::nullopt, false) },
            { "interpolation", interpolationOf(keys.interpolation) } });
        channels->push_back(boost::json::object{ { "sampler", samplers->size() - 1 }, { "target", { { "node", made_.skins.holderOf(keys.node) }, { "path", "weights" } } } });
    }
}

std::optional<std::size_t> AnimationWriter::addAnimation(const std::string& clip, const Keyed& keyed) {
    using Path = Channel::Path;
    const std::string where = clip.empty() ? std::string() : " in the clip " + clip;
    const auto keysOf = [&where](const std::string& node) { return "the keys of node " + node + where; };
    boost::json::array samplers;
    boost::json::array channels;
    for (const Channel& channel : keyed.channels) {
        if (channel.node >= scene_.nodes.size() || channel.times.empty()) {
            continue;
        }
        const std::string& name = scene_.nodes[channel.node].name;
        if (!evenKeys(channel)) {
            made_.notes->push_back(keysOf(name) + " do not each have a value, so they are left out");
            continue;
        }
        if (channel.path == Path::Translation || channel.path == Path::Rotation || channel.path == Path::Scale) {
            const std::size_t times = made_.buffer->addFloats(channel.times, 1, std::nullopt, true);
            const std::size_t width = channel.path == Path::Rotation ? 4 : 3;
            const std::size_t sampler = addSampler(channel, times, 0, width, 1.0F, &samplers);
            channels.push_back(boost::json::object{ { "sampler", sampler },
                { "target", { { "node", channel.node }, { "path", placementPathOf(channel.path) } } } });
            continue;
        }
        const std::vector<Pointer> pointers = pointersOf(channel);
        if (pointers.empty()) {
            made_.notes->push_back(keysOf(name) + " on a camera or light that cannot hold them are left out");
            continue;
        }
        made_.use("KHR_animation_pointer");
        const std::size_t times = made_.buffer->addFloats(channel.times, 1, std::nullopt, true);
        for (const Pointer& pointer : pointers) {
            const std::size_t sampler = addSampler(channel, times, pointer.first, pointer.width, pointer.factor, &samplers);
            const boost::json::object target{ { "path", "pointer" },
                { "extensions", { { "KHR_animation_pointer", { { "pointer", pointer.path } } } } } };
            channels.push_back(boost::json::object{ { "sampler", sampler }, { "target", target } });
        }
    }
    addWeightKeys(keyed.weightKeys, where, &samplers, &channels);
    const std::size_t placed = channels.size();
    boost::json::object fields = constraints_.addKeys(keyed.constraintKeys, clip.empty() ? "the scene's keys" : "the clip " + clip + "'s keys", made_.buffer, &samplers,
        &channels, made_.notes);
    if (channels.size() > placed) {
        made_.use("KHR_animation_pointer");
    }
    if (channels.empty()) {
        // glTF has no animation without a channel
        if (!clip.empty()) {
            made_.notes->push_back("the clip " + clip + " keys nothing a file holds, so it is left out");
        }
        return std::nullopt;
    }
    boost::json::object animation;
    if (!clip.empty()) {
        animation["name"] = clip;
    }
    animation["channels"] = std::move(channels);
    animation["samplers"] = std::move(samplers);
    if (!fields.empty()) {
        animation["extensions"] = boost::json::object{ { "V3D_rig", std::move(fields) } };
    }
    boost::json::value& animations = (*made_.document)["animations"];
    boost::json::array& listed = animations.is_array() ? animations.as_array() : animations.emplace_array();
    listed.push_back(std::move(animation));
    return listed.size() - 1;
}

};  // namespace v3d::interchange::gltf::internal
