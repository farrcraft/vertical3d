/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/interchange/Channel.h>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace v3d::editor::scene::exchange {

/**
 * The curves of more than one key that drive one part of an item, each by its path.
 **/
using Moving = std::vector<std::pair<std::string, const v3d::animation::Curve*>>;

/**
 * The interpolation of a channel that holds curves' keys exactly, or none when no channel does.
 *
 * The curves have to be keyed on the same frames. A step is held only by a step channel, and holds
 * no line or cubic. A line is held by a linear channel, or by a cubic spline whose tangents run
 * along it, so a mix of lines and cubics is a cubic spline.
 *
 * @param moving at least one curve
 **/
std::optional<v3d::interchange::Channel::Interpolation> interpolationOf(const Moving& moving);

/**
 * The slope a curve arrives at or leaves a key with, in value per frame. A Bezier key has its
 * own, and a line's runs along it. There is none before the first key, after the last or along
 * a step.
 **/
float slopeOf(const std::vector<v3d::animation::Curve::Key>& keys, std::size_t key, bool arriving);

/**
 * A curve's key from a channel's.
 *
 * @param made the key's frame and value, and the channel's tangents in value per second
 * @param sloped whether a cubic spline's tangents are ones the curve can have. It has automatic
 *        slopes otherwise
 * @param rate the frames a second of the curve
 **/
v3d::animation::Curve::Key keyOf(v3d::interchange::Channel::Interpolation interpolation, v3d::animation::Curve::Key made, bool sloped, float rate);

/**
 * The frames a motion is sampled on: its first, every whole frame after that, and its last. The
 * first and the last need not be whole.
 **/
std::vector<float> framesOver(float first, float last);

};  // namespace v3d::editor::scene::exchange
