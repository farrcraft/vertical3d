/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Playing.h"

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Skeleton.h>
#include <api/ecs/component/Mixer.h>
#include <api/render/realtime/resource/MeshRegistry.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace diorama {

v3d::animation::Mixer::Start looping(std::uint32_t index, const std::vector<v3d::animation::Clip>& clips) {
    const v3d::animation::Clip& clip = clips.at(index);
    float begin = clip.duration;
    for (const v3d::animation::Channel& channel : clip.channels) {
        if (!channel.times.empty()) {
            begin = std::min(begin, channel.times.front());
        }
    }
    return { .clip = index, .begin = begin, .end = clip.duration, .loops = true };
}

v3d::ecs::component::Mixer playing(const boost::shared_ptr<const v3d::render::realtime::resource::MeshRegistry::Skin>& skin) {
    v3d::ecs::component::Mixer mixer;
    // each points into the skin and keeps all of it, so the clips outlive the registry's entry
    mixer.clips = boost::shared_ptr<const std::vector<v3d::animation::Clip>>(skin, &skin->clips);
    mixer.skeleton = boost::shared_ptr<const v3d::animation::Skeleton>(skin, &skin->skeleton);
    if (!skin->clips.empty()) {
        mixer.mixer.play(0, looping(0, skin->clips));
    }
    return mixer;
}

};  // namespace diorama
