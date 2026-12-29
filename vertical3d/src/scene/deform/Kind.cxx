/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Kind.h"

#include <vector>

#include "Deformer.h"
#include "Reference.h"

namespace v3d::editor::scene::deform {

/**
 **/
bool Kind::binds() const noexcept {
    return false;
}

/**
 **/
bool Kind::blends() const noexcept {
    return false;
}

/**
 **/
std::vector<Reference> Kind::references(const Deformer& /*deformer*/) const {
    return {};
}

};  // namespace v3d::editor::scene::deform
