/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <string>
#include <vector>

namespace v3d::editor::scene::exchange::cutout {

/**
 * Add the curves of one part of a 2D joint, measured from its rest, with angles in degrees.
 *
 * A key at a time in seconds goes on the frame at that time. One on the frame of the key before it
 * is left out. Cubic spline keys keep the file's tangents as slopes.
 *
 * @param rate the frames a second of the curves
 * @return nothing, or why the keys cannot be curves, which adds none
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> addKeys(const v3d::animation::rig::Clip::JointChannel& channel, const item::flat::Placement& rest, float rate,
    Curves* curves);

/**
 * What a clip keys that the editor cannot, in words, such as "the colours of slots". It is empty
 * for a clip that keys joints alone.
 **/
std::vector<std::string> unkeyed(const v3d::animation::rig::Clip& clip);

};  // namespace v3d::editor::scene::exchange::cutout
