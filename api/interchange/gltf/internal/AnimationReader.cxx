/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "AnimationReader.h"

#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/Light.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "ConstraintReader.h"
#include "Figures.h"

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <boost/json.hpp>
#include <cgltf.h>  // NOLINT(build/include_order)
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

AnimationReader::AnimationReader(const cgltf_data& data, const Figures& figures, const ConstraintReader& constraints, const Scene& scene,
    const Indices& indices, std::vector<std::string>* notes) :
    data_(data),
    figures_(figures),
    constraints_(constraints),
    scene_(scene),
    nodes_(indices.nodes),
    cameras_(indices.cameras),
    lights_(indices.lights),
    notes_(notes) {
}

clip::Clip AnimationReader::read(std::span<const cgltf_animation* const> animations) {
    for (const cgltf_animation* animation : animations) {
        addAnimation(*animation);
    }
    joinPointers();
    made_.constraintKeys = constraints_.keysOf(animations);
    return std::move(made_);
}

void AnimationReader::addAnimation(const cgltf_animation& animation) {
    for (cgltf_size index = 0; index < animation.channels_count; index++) {
        const cgltf_animation_channel& channel = animation.channels[index];
        if (channel.sampler == nullptr || figures_.keys(channel) || constraints_.keys(channel)) {
            continue;
        }
        if (channel.target_node == nullptr) {
            const std::optional<std::string> pointer = pointerOf(channel);
            if (pointer) {
                addPointer(channel, pointer.value());
            }
            continue;
        }
        const auto node = nodes_.find(channel.target_node);
        if (node == nodes_.end()) {
            continue;
        }
        Channel read;
        read.node = node->second;
        if (channel.target_path == cgltf_animation_path_type_translation) {
            read.path = Channel::Path::Translation;
        } else if (channel.target_path == cgltf_animation_path_type_rotation) {
            read.path = Channel::Path::Rotation;
        } else if (channel.target_path == cgltf_animation_path_type_scale) {
            read.path = Channel::Path::Scale;
        } else {
            addWeightKeys(*channel.sampler, read.node);
            continue;
        }
        if (!keyed_.insert({ read.node, read.path }).second) {
            notes_->push_back("node " + scene_.nodes[read.node].name +
                " has a part keyed by more than one channel, and only the first is read");
            continue;
        }
        readKeys(*channel.sampler, read.path == Channel::Path::Rotation ? 4 : 3, &read);
        made_.channels.push_back(std::move(read));
    }
}

void AnimationReader::addWeightKeys(const cgltf_animation_sampler& sampler, std::size_t node) {
    const std::string what = "node " + scene_.nodes[node].name;
    if (std::ranges::contains(made_.weightKeys, node, &WeightKeys::node)) {
        notes_->push_back(what + " has morph weights keyed by more than one channel, and only the first is read");
        return;
    }
    WeightKeys keys;
    keys.node = node;
    keys.interpolation = interpolationOf(sampler);
    std::vector<float> outputs;
    if (sampler.input != nullptr && sampler.output != nullptr) {
        keys.times.resize(sampler.input->count);
        cgltf_accessor_unpack_floats(sampler.input, keys.times.data(), keys.times.size());
        outputs.resize(sampler.output->count);
        cgltf_accessor_unpack_floats(sampler.output, outputs.data(), outputs.size());
    }
    const std::size_t targets = scene_.nodes[node].mesh ? scene_.meshes[*scene_.nodes[node].mesh].targets.size() : 0;
    if (keys.interpolation == Channel::Interpolation::CubicSpline) {
        // each key is every weight's tangent in, then every weight, then every tangent out
        const std::array<std::vector<float>*, 3> parts{ &keys.inTangents, &keys.values, &keys.outTangents };
        for (std::size_t index = 0; targets > 0 && index < outputs.size(); index++) {
            parts[(index / targets) % parts.size()]->push_back(outputs[index]);
        }
    } else {
        keys.values = std::move(outputs);
    }
    if (!fits(keys, targets)) {
        notes_->push_back(what + " has keyed morph weights that do not match its mesh's targets, so they are left out");
        return;
    }
    made_.weightKeys.push_back(std::move(keys));
}

std::optional<std::size_t> AnimationReader::weighedBy(std::string_view pointer) const {
    constexpr std::string_view NODES = "/nodes/";
    constexpr std::string_view WEIGHTS = "/weights";
    if (!pointer.starts_with(NODES) || !pointer.ends_with(WEIGHTS) || pointer.size() < NODES.size() + WEIGHTS.size()) {
        return std::nullopt;
    }
    const std::optional<std::size_t> index = indexOf(pointer.substr(NODES.size(), pointer.size() - NODES.size() - WEIGHTS.size()));
    if (!index || index.value() >= data_.nodes_count || !nodes_.contains(&data_.nodes[index.value()])) {
        return std::nullopt;
    }
    return nodes_.at(&data_.nodes[index.value()]);
}

std::optional<std::string> AnimationReader::pointerOf(const cgltf_animation_channel& channel) {
    // cgltf keeps an extension it has no struct for as JSON text
    for (cgltf_size extension = 0; extension < channel.extensions_count; extension++) {
        const cgltf_extension& found = channel.extensions[extension];
        if (found.name == nullptr || found.data == nullptr || std::string_view(found.name) != "KHR_animation_pointer") {
            continue;
        }
        boost::system::error_code error;
        const boost::json::value parsed = boost::json::parse(found.data, error);
        const boost::json::value* pointer = !error && parsed.is_object() ? parsed.as_object().if_contains("pointer") : nullptr;
        if (pointer != nullptr && pointer->is_string()) {
            return std::string(pointer->as_string());
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> AnimationReader::indexOf(std::string_view text) {
    std::size_t index = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), index);
    if (error != std::errc() || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return index;
}

std::optional<AnimationReader::Target> AnimationReader::targetOf(std::string_view pointer) const {
    if (!pointer.starts_with('/')) {
        return std::nullopt;
    }
    std::vector<std::string_view> parts;
    for (std::size_t start = 1; start <= pointer.size();) {
        const std::size_t end = std::min(pointer.find('/', start), pointer.size());
        parts.push_back(pointer.substr(start, end - start));
        start = end + 1;
    }
    const std::span<const std::string_view> all(parts);
    if (parts.size() >= 2 && parts[0] == "nodes") {
        return nodeTarget(all.subspan(1));
    }
    if (parts.size() >= 2 && parts[0] == "cameras") {
        return cameraTarget(all.subspan(1));
    }
    if (parts.size() >= 3 && parts[0] == "extensions" && parts[1] == "KHR_lights_punctual" && parts[2] == "lights") {
        return lightTarget(all.subspan(3));
    }
    return std::nullopt;
}

std::optional<AnimationReader::Target> AnimationReader::nodeTarget(std::span<const std::string_view> parts) const {
    const std::optional<std::size_t> index = parts.size() == 2 ? indexOf(parts[0]) : std::nullopt;
    if (!index || index.value() >= data_.nodes_count || !nodes_.contains(&data_.nodes[index.value()])) {
        return std::nullopt;
    }
    Target target{ .nodes = { nodes_.at(&data_.nodes[index.value()]) }, .path = Channel::Path::Translation, .first = 0, .width = 3, .factor = 1.0F };
    if (parts[1] == "scale") {
        target.path = Channel::Path::Scale;
    } else if (parts[1] == "rotation") {
        target.path = Channel::Path::Rotation;
        target.width = 4;
    } else if (parts[1] != "translation") {
        return std::nullopt;
    }
    return target;
}

std::optional<AnimationReader::Target> AnimationReader::cameraTarget(std::span<const std::string_view> parts) const {
    const std::optional<std::size_t> index = parts.size() == 3 ? indexOf(parts[0]) : std::nullopt;
    if (!index || index.value() >= data_.cameras_count || !cameras_.contains(&data_.cameras[index.value()])) {
        return std::nullopt;
    }
    const cgltf_camera& source = data_.cameras[index.value()];
    const bool perspective = source.type != cgltf_camera_type_orthographic;
    if (parts[1] != (perspective ? "perspective" : "orthographic")) {
        return std::nullopt;
    }
    const std::string_view property = parts[2];
    Target target{ .nodes = {}, .path = Channel::Path::Clipping, .first = 0, .width = 1, .factor = 1.0F };
    if (perspective && property == "yfov") {
        target.path = Channel::Path::Yfov;
    } else if (!perspective && (property == "xmag" || property == "ymag")) {
        target.path = Channel::Path::Magnification;
        target.first = property == "xmag" ? 0 : 1;
    } else if (property == "znear" || property == "zfar") {
        target.first = property == "znear" ? 0 : 1;
    } else {
        return std::nullopt;
    }
    const std::size_t camera = cameras_.at(&source);
    for (std::size_t node = 0; node < scene_.nodes.size(); node++) {
        if (scene_.nodes[node].camera == camera) {
            target.nodes.push_back(node);
        }
    }
    return target;
}

std::optional<AnimationReader::Target> AnimationReader::lightTarget(std::span<const std::string_view> parts) const {
    const std::optional<std::size_t> index = parts.size() >= 2 ? indexOf(parts[0]) : std::nullopt;
    if (!index || index.value() >= data_.lights_count || !lights_.contains(&data_.lights[index.value()])) {
        return std::nullopt;
    }
    const cgltf_light& source = data_.lights[index.value()];
    const std::span<const std::string_view> property = parts.subspan(1);
    Target target{ .nodes = {}, .path = Channel::Path::Cone, .first = 0, .width = 1, .factor = 1.0F };
    if (property.size() == 1 && property[0] == "color") {
        target.path = Channel::Path::Colour;
        target.width = 3;
    } else if (property.size() == 1 && property[0] == "intensity") {
        target.path = Channel::Path::Intensity;
        target.factor = 1.0F / LUMENS_PER_WATT;
    } else if (source.type == cgltf_light_type_spot && property.size() == 2 && property[0] == "spot" &&
        (property[1] == "outerConeAngle" || property[1] == "innerConeAngle")) {
        target.first = property[1] == "outerConeAngle" ? 0 : 1;
    } else {
        return std::nullopt;
    }
    const std::size_t light = lights_.at(&source);
    for (std::size_t node = 0; node < scene_.nodes.size(); node++) {
        if (scene_.nodes[node].light == light) {
            target.nodes.push_back(node);
        }
    }
    return target;
}

void AnimationReader::addPointer(const cgltf_animation_channel& channel, std::string_view pointer) {
    if (const std::optional<std::size_t> node = weighedBy(pointer)) {
        addWeightKeys(*channel.sampler, *node);
        return;
    }
    const std::optional<Target> target = targetOf(pointer);
    if (!target) {
        notes_->push_back("the keys of " + std::string(pointer) + " are left out, since the reader does not take them");
        return;
    }
    // cgltf checks the counts of a channel that names a node, and of no other
    const cgltf_animation_sampler& sampler = *channel.sampler;
    const cgltf_size each = sampler.interpolation == cgltf_interpolation_type_cubic_spline ? 3 : 1;
    if (sampler.input == nullptr || sampler.output == nullptr || cgltf_num_components(sampler.output->type) != target->width ||
        sampler.output->count != sampler.input->count * each) {
        notes_->push_back("the keys of " + std::string(pointer) + " do not each have a value, so they are left out");
        return;
    }
    Channel keys;
    keys.path = target->path;
    readKeys(sampler, target->width, &keys);
    for (auto* values : { &keys.values, &keys.inTangents, &keys.outTangents }) {
        for (glm::vec4& value : *values) {
            value *= target->factor;
        }
    }
    for (const std::size_t node : target->nodes) {
        const bool whole = target->path == Channel::Path::Translation || target->path == Channel::Path::Rotation ||
            target->path == Channel::Path::Scale;
        const bool again = whole ? !keyed_.insert({ node, target->path }).second :
            std::ranges::any_of(pointed_, [&](const Pointed& other) {
                return other.node == node && other.path == target->path && other.first == target->first;
            });
        if (again) {
            notes_->push_back("node " + scene_.nodes[node].name + " has a part keyed by more than one channel, and only the first is read");
            continue;
        }
        if (whole) {
            Channel read = keys;
            read.node = node;
            made_.channels.push_back(std::move(read));
        } else {
            pointed_.push_back({ .node = node, .path = target->path, .first = target->first, .width = target->width, .keys = keys });
        }
    }
}

void AnimationReader::joinPointers() {
    std::set<std::pair<std::size_t, Channel::Path>> joined;
    for (const Pointed& first : pointed_) {
        if (!joined.insert({ first.node, first.path }).second) {
            continue;
        }
        const std::size_t count = first.keys.times.size();
        const bool cubic = first.keys.interpolation == Channel::Interpolation::CubicSpline;
        Channel channel;
        channel.node = first.node;
        channel.path = first.path;
        channel.interpolation = first.keys.interpolation;
        channel.times = first.keys.times;
        // a number no pointer keys holds its value at rest
        channel.values.assign(count, restOf(first.node, first.path));
        if (cubic) {
            channel.inTangents.assign(count, glm::vec4(0.0F));
            channel.outTangents.assign(count, glm::vec4(0.0F));
        }
        for (const Pointed& part : pointed_) {
            if (part.node != first.node || part.path != first.path) {
                continue;
            }
            if (part.keys.times != first.keys.times || part.keys.interpolation != first.keys.interpolation) {
                notes_->push_back("node " + scene_.nodes[first.node].name +
                    " has a part whose numbers are keyed at different times, and only the first is read");
                continue;
            }
            place(part, &channel);
        }
        made_.channels.push_back(std::move(channel));
    }
}

void AnimationReader::place(const Pointed& part, Channel* channel) {
    const bool cubic = channel->interpolation == Channel::Interpolation::CubicSpline;
    for (std::size_t key = 0; key < channel->times.size(); key++) {
        for (std::size_t index = 0; index < part.width; index++) {
            const auto to = static_cast<glm::length_t>(part.first + index);
            const auto from = static_cast<glm::length_t>(index);
            channel->values[key][to] = part.keys.values[key][from];
            if (cubic) {
                channel->inTangents[key][to] = part.keys.inTangents[key][from];
                channel->outTangents[key][to] = part.keys.outTangents[key][from];
            }
        }
    }
}

glm::vec4 AnimationReader::restOf(std::size_t node, Channel::Path path) const {
    const Node& at = scene_.nodes[node];
    if (at.camera) {
        const Camera& camera = scene_.cameras[*at.camera];
        if (path == Channel::Path::Magnification) {
            return glm::vec4(camera.magnification, 0.0F, 0.0F);
        }
        if (path == Channel::Path::Clipping) {
            return glm::vec4(camera.clipping, 0.0F, 0.0F);
        }
    }
    if (at.light && path == Channel::Path::Cone) {
        const Light& light = scene_.lights[*at.light];
        return glm::vec4(light.outerCone, light.innerCone, 0.0F, 0.0F);
    }
    return glm::vec4(0.0F);
}

Channel::Interpolation AnimationReader::interpolationOf(const cgltf_animation_sampler& sampler) {
    if (sampler.interpolation == cgltf_interpolation_type_step) {
        return Channel::Interpolation::Step;
    }
    return sampler.interpolation == cgltf_interpolation_type_cubic_spline ? Channel::Interpolation::CubicSpline : Channel::Interpolation::Linear;
}

void AnimationReader::readKeys(const cgltf_animation_sampler& sampler, cgltf_size width, Channel* channel) {
    channel->interpolation = interpolationOf(sampler);
    channel->times.resize(sampler.input->count);
    for (cgltf_size key = 0; key < sampler.input->count; key++) {
        cgltf_accessor_read_float(sampler.input, key, &channel->times[key], 1);
    }
    std::vector<glm::vec4> outputs(sampler.output->count, glm::vec4(0.0F));
    for (cgltf_size value = 0; value < outputs.size(); value++) {
        cgltf_accessor_read_float(sampler.output, value, glm::value_ptr(outputs[value]), width);
    }
    if (channel->interpolation != Channel::Interpolation::CubicSpline) {
        channel->values = std::move(outputs);
        return;
    }
    for (std::size_t key = 0; (key * 3) + 2 < outputs.size(); key++) {
        channel->inTangents.push_back(outputs[key * 3]);
        channel->values.push_back(outputs[(key * 3) + 1]);
        channel->outTangents.push_back(outputs[(key * 3) + 2]);
    }
}

};  // namespace v3d::interchange::gltf::internal
