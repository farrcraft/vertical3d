/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Exported.h"

#include <api/animation/Channel.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Pose.h>
#include <api/interchange/Channel.h>
#include <api/interchange/figure/Figure.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/exchange/motion/Driven.h>
#include <vertical3d/src/scene/exchange/motion/Part.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::cutout {

namespace {

namespace rig = v3d::animation::rig;
namespace flat = item::flat;
using Path = rig::Clip::JointChannel::Path;

/**
 * Where a pose puts a 2D joint in its parent's space, in the rig's terms.
 **/
rig::Pose::Joint standing(const Pose& pose) {
    const flat::Pose held = pose.flat.value_or(flat::Pose());
    return flat::engine(held.stands(), held.inherit);
}

/**
 * One part of a joint as a rig's clip keys it. An angle is one number, so it is a sum as the rest
 * are, and a turn past half a circle is kept.
 **/
motion::Part partOf(Path path) {
    switch (path) {
        case Path::Translation:
            return { .paths = { "translation.x", "translation.y" }, .of = [](const Pose& pose) { return glm::vec4(standing(pose).translation, 0.0F, 0.0F); } };
        case Path::Rotation:
            return { .paths = { "rotation" }, .of = [](const Pose& pose) { return glm::vec4(standing(pose).rotation, 0.0F, 0.0F, 0.0F); } };
        case Path::Scale:
            return { .paths = { "scale.x", "scale.y" }, .of = [](const Pose& pose) { return glm::vec4(standing(pose).scale, 0.0F, 0.0F); } };
        case Path::Shear:
            return { .paths = { "shear.x", "shear.y" }, .of = [](const Pose& pose) { return glm::vec4(standing(pose).shear, 0.0F, 0.0F); } };
    }
    return {};
}

v3d::animation::Channel::Interpolation interpolationOf(interchange::Channel::Interpolation interpolation) {
    switch (interpolation) {
        case interchange::Channel::Interpolation::Step:
            return v3d::animation::Channel::Interpolation::Step;
        case interchange::Channel::Interpolation::Linear:
            return v3d::animation::Channel::Interpolation::Linear;
        case interchange::Channel::Interpolation::CubicSpline:
            return v3d::animation::Channel::Interpolation::CubicSpline;
    }
    return v3d::animation::Channel::Interpolation::Linear;
}

rig::Clip::Keys<glm::vec2> keysOf(const interchange::Channel& channel) {
    rig::Clip::Keys<glm::vec2> keys{ .interpolation = interpolationOf(channel.interpolation), .times = channel.times, .values = {} };
    const bool cubic = channel.interpolation == interchange::Channel::Interpolation::CubicSpline;
    for (std::size_t key = 0; key < channel.values.size(); key++) {
        if (cubic) {
            keys.values.emplace_back(channel.inTangents[key]);
        }
        keys.values.emplace_back(channel.values[key]);
        if (cubic) {
            keys.values.emplace_back(channel.outTangents[key]);
        }
    }
    return keys;
}

};  // namespace

/**
 **/
Exported::Exported(const Scene& scene, const Locate& locate, std::vector<std::string>* notes) : scene_(scene) {
    for (const boost::shared_ptr<flat::Figure>& figure : figuresOf(scene)) {
        std::expected<figure::Translation, v3d::type::Failure> translation = figure::Translation::of(figure::Source::of(scene, *figure));
        const bool jointed = translation && !translation->rig.joints.empty();
        if (!jointed) {
            notes->push_back("figure " + figure->name() + " is written as a group, since " + (translation ? "it has no joints" : translation.error().reason));
            continue;
        }
        if (translation->skin(figure->setup()) != 0) {
            notes->push_back("figure " + figure->name() + " wears the skin " + figure->setup().shown().name +
                ", and the file does not say which one is worn, so it is read wearing " + translation->rig.skins.front().name);
        }
        for (rig::Image& image : translation->rig.images) {
            image.texture = locate(image.texture);
        }
        Made made{ .translation = std::move(*translation), .clip = { .name = CLIP } };
        for (const boost::shared_ptr<flat::Joint>& joint : flatJoints(scene, figure)) {
            if (const std::optional<std::size_t> place = made.translation.joints.of(joint->documentId())) {
                addKeys(*joint, *place, &made.clip);
                joints_.insert(joint->documentId());
            }
        }
        made_.push_back(std::move(made));
    }
}

/**
 **/
bool Exported::joint(const item::Item& item) const {
    return joints_.contains(item.documentId());
}

/**
 **/
void Exported::addKeys(const flat::Joint& joint, std::size_t place, rig::Clip* clip) const {
    const float rate = scene_.timeline().rate;
    const Curves curves = scene_.curves(joint.id());
    const motion::Driven driven(joint, curves, rate);
    Pose rest = pose(joint);
    rest.flat = flat::Pose{ .rest = joint.pose().rest, .inherit = joint.pose().inherit };
    for (const Path path : { Path::Translation, Path::Rotation, Path::Scale, Path::Shear }) {
        const motion::Part part = partOf(path);
        std::optional<interchange::Channel> channel = driven.channel(part);
        if (channel && channel->times.front() < 0.0F) {
            // a file's time starts at 0, so what comes before it is left out
            channel = driven.sampled(part, 0.0F, std::max(0.0F, channel->times.back() * rate));
        }
        if (!channel && part.of(pose(joint)) != part.of(rest)) {
            // a part that is posed and has no curve stands there at every frame
            channel = interchange::Channel();
            channel->times.push_back(0.0F);
            channel->values.push_back(part.of(pose(joint)));
        }
        if (channel) {
            clip->duration = std::max(clip->duration, channel->times.back());
            clip->joints.push_back({ .joint = static_cast<std::uint16_t>(place), .path = path, .keys = keysOf(*channel) });
        }
    }
}

/**
 **/
std::vector<interchange::figure::Figure> Exported::figures(const std::unordered_map<std::int64_t, std::size_t>& nodes) const {
    std::vector<interchange::figure::Figure> figures;
    for (const Made& made : made_) {
        interchange::figure::Figure figure{ .rig = made.translation.rig, .clips = {}, .joints = {} };
        if (!made.clip.joints.empty()) {
            figure.clips.push_back(made.clip);
        }
        for (const std::int64_t joint : made.translation.joints.ids()) {
            figure.joints.push_back(nodes.at(joint));
        }
        figures.push_back(std::move(figure));
    }
    return figures;
}

};  // namespace v3d::editor::scene::exchange::cutout
