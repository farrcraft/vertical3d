/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/ecs/component/Mixer.h>
#include <api/render/realtime/resource/MeshRegistry.h>

#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace diorama {

/**
 * How a clip is played over and over with no pause between.
 *
 * The part that plays starts at the clip's first key. An export keys a frame at its number over the
 * frame rate, so a clip that starts at frame 1 has no key at zero. Played from zero, it would stand
 * still for a frame each time round.
 *
 * @param index the clip to play
 * @param clips the model's clips, which hold the index
 **/
v3d::animation::Mixer::Start looping(std::uint32_t index, const std::vector<v3d::animation::Clip>& clips);

/**
 * What an entity that draws a skinned model plays: the model's first clip, looping. A model with no
 * clips plays nothing, and stands in its rest pose.
 *
 * @param skin the skin of the model's registry entry, which is not null
 **/
v3d::ecs::component::Mixer playing(const boost::shared_ptr<const v3d::render::realtime::resource::MeshRegistry::Skin>& skin);

};  // namespace diorama
