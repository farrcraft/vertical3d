/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Curve.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

namespace v3d::animation {

namespace {

/**
 * The slope of an automatic key that has a key either side of it, in value per frame.
 **/
float slopeOf(const Curve::Key& before, const Curve::Key& key, const Curve::Key& after) {
    const float arriving = (key.value - before.value) / (key.frame - before.frame);
    const float leaving = (after.value - key.value) / (after.frame - key.frame);
    const bool rises = arriving > 0.0F && leaving > 0.0F;
    const bool falls = arriving < 0.0F && leaving < 0.0F;
    if (!rises && !falls) {
        return 0.0F;
    }
    // a cubic whose end slopes are at most three times its line's slope never turns back between
    // its ends
    const float steepest = 3.0F * std::min(std::fabs(arriving), std::fabs(leaving));
    const float across = (after.value - before.value) / (after.frame - before.frame);
    return std::clamp(across, -steepest, steepest);
}

};  // namespace

/**
 **/
Curve::Curve() {
}

/**
 **/
std::expected<void, v3d::type::Failure> Curve::validate(const std::vector<Key>& keys) {
    for (std::size_t index = 0; index < keys.size(); index++) {
        const Key& key = keys[index];
        if (!std::isfinite(key.frame) || !std::isfinite(key.value) || !std::isfinite(key.in) || !std::isfinite(key.out)) {
            return v3d::type::fail("the key at index " + std::to_string(index) + " is not finite");
        }
        if (index > 0 && !(keys[index - 1].frame + SAME_FRAME < key.frame)) {
            return v3d::type::fail("the key at index " + std::to_string(index) + " does not come after the one before it");
        }
    }
    return {};
}

/**
 **/
Curve::Curve(const std::vector<Key>& keys) :
    keys_(keys) {
    if (const std::expected<void, v3d::type::Failure> valid = validate(keys_); !valid) {
        throw std::invalid_argument(valid.error().reason);
    }
    smooth();
}

/**
 **/
float Curve::sample(float frame) const {
    if (keys_.empty()) {
        return 0.0F;
    }
    const Key& first = keys_.front();
    const Key& last = keys_.back();
    if (!std::isfinite(frame) || frame <= first.frame) {
        return first.value;
    }
    if (frame >= last.frame) {
        return last.value;
    }
    const auto after = std::upper_bound(keys_.begin(), keys_.end(), frame,
        [](float at, const Key& key) { return at < key.frame; });
    const Key& to = *after;
    const Key& from = *(after - 1);
    const float span = to.frame - from.frame;
    const float along = (frame - from.frame) / span;
    switch (from.interpolation) {
        case Interpolation::Step:
            return from.value;
        case Interpolation::Linear:
            return from.value + ((to.value - from.value) * along);
        case Interpolation::Bezier:
            break;
    }
    // a cubic Hermite segment, whose slopes are scaled from per frame to per segment
    const float squared = along * along;
    const float cubed = squared * along;
    const float start = (2.0F * cubed) - (3.0F * squared) + 1.0F;
    const float leave = cubed - (2.0F * squared) + along;
    const float end = (-2.0F * cubed) + (3.0F * squared);
    const float arrive = cubed - squared;
    return (start * from.value) + (leave * span * from.out) + (end * to.value) + (arrive * span * to.in);
}

/**
 **/
void Curve::set(float frame, float value) {
    const auto at = std::lower_bound(keys_.begin(), keys_.end(), frame - SAME_FRAME,
        [](const Key& key, float least) { return key.frame < least; });
    if (at != keys_.end() && std::fabs(at->frame - frame) <= SAME_FRAME) {
        at->value = value;
    } else {
        keys_.insert(at, Key{ .frame = frame, .value = value });
    }
    smooth();
}

/**
 **/
bool Curve::remove(float frame) {
    const auto at = std::find_if(keys_.begin(), keys_.end(),
        [frame](const Key& key) { return std::fabs(key.frame - frame) <= SAME_FRAME; });
    if (at == keys_.end()) {
        return false;
    }
    keys_.erase(at);
    smooth();
    return true;
}

/**
 **/
std::size_t Curve::shift(const std::vector<float>& frames, float offset) {
    if (!std::isfinite(offset)) {
        return 0;
    }
    const auto chosen = [&frames](float frame) {
        return std::any_of(frames.begin(), frames.end(), [frame](float each) { return std::fabs(each - frame) <= SAME_FRAME; });
    };
    std::vector<Key> moved;
    std::vector<Key> kept;
    for (const Key& key : keys_) {
        if (chosen(key.frame)) {
            moved.push_back(key);
            moved.back().frame += offset;
        } else {
            kept.push_back(key);
        }
    }
    if (moved.empty()) {
        return 0;
    }
    std::erase_if(kept, [&moved](const Key& key) {
        return std::any_of(moved.begin(), moved.end(), [&key](const Key& landed) { return std::fabs(landed.frame - key.frame) <= SAME_FRAME; });
    });
    kept.insert(kept.end(), moved.begin(), moved.end());
    std::sort(kept.begin(), kept.end(), [](const Key& first, const Key& second) { return first.frame < second.frame; });
    keys_ = kept;
    smooth();
    return moved.size();
}

/**
 **/
bool Curve::slopes(float frame, const Slopes& given) {
    if (!std::isfinite(given.in) || !std::isfinite(given.out)) {
        return false;
    }
    const auto at = std::find_if(keys_.begin(), keys_.end(),
        [frame](const Key& key) { return std::fabs(key.frame - frame) <= SAME_FRAME; });
    if (at == keys_.end()) {
        return false;
    }
    at->in = given.in;
    at->out = given.out;
    at->automatic = false;
    return true;
}

/**
 **/
bool Curve::empty() const noexcept {
    return keys_.empty();
}

/**
 **/
const std::vector<Curve::Key>& Curve::keys() const noexcept {
    return keys_;
}

/**
 **/
void Curve::smooth() {
    for (std::size_t index = 0; index < keys_.size(); index++) {
        Key& key = keys_[index];
        if (!key.automatic) {
            continue;
        }
        float slope = 0.0F;
        if (index > 0 && index + 1 < keys_.size()) {
            slope = slopeOf(keys_[index - 1], key, keys_[index + 1]);
        }
        key.in = slope;
        key.out = slope;
    }
}

};  // namespace v3d::animation
