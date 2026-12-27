/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/rig/write/Document.h>

#include <cstddef>
#include <string>

#include "Played.h"

namespace v3d::interchange::rig::write::internal {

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
