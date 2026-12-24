/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bone.h"

#include <cmath>

namespace v3d::editor::scene::item {

/**
 **/
Bone::Bone() {
}

/**
 **/
bool Bone::valid(float length) noexcept {
    return std::isfinite(length) && length >= 0.0F;
}

/**
 **/
float Bone::length() const noexcept {
    return length_;
}

/**
 **/
void Bone::length(float length) noexcept {
    length_ = length;
    changed();
}

};  // namespace v3d::editor::scene::item
