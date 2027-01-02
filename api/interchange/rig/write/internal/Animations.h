/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/rig/write/Document.h>

#include <cstddef>
#include <string>
#include <vector>

#include <boost/json.hpp>

#include "Played.h"
#include "Track.h"

namespace v3d::interchange::rig::write::internal {

/**
 * Add tracks to an animation that is being made, as a channel and a sampler each. One with no
 * channel at all is given one that keys nothing, since glTF requires one.
 *
 * @param tracks what is added
 * @param buffer given the keys
 * @param samplers the animation's samplers
 * @param channels the animation's channels
 **/
void addTracks(const std::vector<Track>& tracks, Buffer* buffer, boost::json::array* samplers, boost::json::array* channels);

/**
 * Add a clip of a rig to a document as an animation.
 *
 * @param name the clip's name
 * @param played what the animation holds, which is not empty
 * @param rig the rig's place among those of the file
 * @param document given the animation
 * @return the animation's index
 **/
std::size_t addAnimation(const std::string& name, const Played& played, std::size_t rig, Document* document);

};  // namespace v3d::interchange::rig::write::internal
