/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChosenKeys.h"

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/FrameKey.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::selection {

namespace {

/**
 * @return whether two keys are the same key
 **/
bool same(const scene::FrameKey& one, const scene::FrameKey& other) {
    return one.item == other.item && std::fabs(one.frame - other.frame) <= v3d::animation::Curve::SAME_FRAME;
}

};  // namespace

/**
 **/
const std::vector<scene::FrameKey>& ChosenKeys::all() const noexcept {
    return keys_;
}

/**
 **/
bool ChosenKeys::has(const scene::FrameKey& key) const {
    return std::ranges::any_of(keys_, [&key](const scene::FrameKey& each) { return same(each, key); });
}

/**
 **/
void ChosenKeys::choose(const scene::FrameKey& key) {
    if (!has(key)) {
        keys_ = { key };
    }
}

/**
 **/
void ChosenKeys::clear() {
    keys_.clear();
}

/**
 **/
void ChosenKeys::drop(const std::vector<scene::FrameKey>& keys) {
    std::erase_if(keys_, [&keys](const scene::FrameKey& key) {
        return std::ranges::any_of(keys, [&key](const scene::FrameKey& each) { return same(each, key); });
    });
}

/**
 **/
void ChosenKeys::moved(int frames) {
    for (scene::FrameKey& key : keys_) {
        key.frame += static_cast<float>(frames);
    }
}

/**
 **/
void ChosenKeys::prune(const scene::Scene& scene) {
    std::erase_if(keys_, [&scene](const scene::FrameKey& key) {
        const boost::shared_ptr<scene::item::Item> item = scene.item(key.item);
        if (!item || !item->selected()) {
            return true;
        }
        const std::vector<float> frames = scene.keyedFrames({ item });
        return std::ranges::none_of(frames, [&key](float frame) { return std::fabs(frame - key.frame) <= v3d::animation::Curve::SAME_FRAME; });
    });
}

};  // namespace v3d::editor::selection
