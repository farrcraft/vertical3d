/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChosenCurveKey.h"

#include <vertical3d/src/scene/CurveKey.h>

#include <optional>

namespace v3d::editor::selection {

/**
 **/
const std::optional<scene::CurveKey>& ChosenCurveKey::key() const noexcept {
    return key_;
}

/**
 **/
void ChosenCurveKey::choose(const std::optional<scene::CurveKey>& key) {
    key_ = key;
}

};  // namespace v3d::editor::selection
