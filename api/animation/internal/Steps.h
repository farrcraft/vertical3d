/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Mixer.h>

#include <span>

namespace v3d::animation::internal {

/** A layer's entries at one step and at the next. **/
struct Steps {
    std::span<const Mixer::Entry> from;
    std::span<const Mixer::Entry> to;
};

};  // namespace v3d::animation::internal
