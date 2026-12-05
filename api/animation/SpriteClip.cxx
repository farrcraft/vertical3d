/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SpriteClip.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::animation {

std::expected<void, v3d::type::Failure> SpriteClip::validate(const std::vector<Frame>& frames) {
    if (frames.empty()) {
        return v3d::type::fail("a sprite clip needs at least one frame");
    }
    for (std::size_t index = 0; index < frames.size(); index++) {
        if (!(frames[index].duration > 0.0F)) {
            return v3d::type::fail("the frame at index " + std::to_string(index) + " is never shown, since its duration is not positive");
        }
    }
    return {};
}

float SpriteClip::total(const std::vector<Frame>& frames) {
    if (const std::expected<void, v3d::type::Failure> valid = validate(frames); !valid) {
        throw std::invalid_argument(valid.error().reason);
    }
    float sum = 0.0F;
    for (const SpriteClip::Frame& frame : frames) {
        sum += frame.duration;
    }
    return sum;
}

SpriteClip::SpriteClip(const std::vector<Frame>& frames, bool loops) :
    frames_(frames),
    clock_(total(frames), loops) {
    ends_.reserve(frames_.size());
    float end = 0.0F;
    for (const Frame& frame : frames_) {
        end += frame.duration;
        ends_.push_back(end);
    }
}

const Clock& SpriteClip::clock() const noexcept {
    return clock_;
}

const SpriteClip::Frame& SpriteClip::frame(float time) const noexcept {
    const float within = clock_.sample(time);
    const auto showing = std::upper_bound(ends_.begin(), ends_.end(), within);
    if (showing == ends_.end()) {
        return frames_.back();
    }
    return frames_[static_cast<std::size_t>(showing - ends_.begin())];
}

const std::vector<SpriteClip::Frame>& SpriteClip::frames() const noexcept {
    return frames_;
}

};  // namespace v3d::animation
