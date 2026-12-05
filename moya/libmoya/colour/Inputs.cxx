/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/colour/Inputs.h>

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/colour/Transform.h>

#include <expected>
#include <string>

namespace v3d::moya::colour {

Inputs::Inputs(const Config & config) : config_(config) {
}

const Transform & Inputs::from(const std::string & space) {
    auto found = made_.find(space);
    if (found == made_.end()) {
        const std::expected<Transform, v3d::type::Failure> made = config_.input(space);
        if (!made) {
            notes_.push_back(made.error().reason + ", so its colours are read in the working space");
        }
        found = made_.emplace(space, made ? *made : config_.working()).first;
    }
    return found->second;
}

};  // namespace v3d::moya::colour
