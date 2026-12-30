/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skinning.h"

#include <api/brep/BRep.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

#include "Split.h"

#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::deform {

/**
 **/
std::string_view name(Skinning::Method method) noexcept {
    return method == Skinning::Method::Linear ? "linear" : "dual_quaternion";
}

/**
 **/
std::optional<Skinning::Method> methodNamed(std::string_view text) noexcept {
    for (const Skinning::Method method : Skinning::METHODS) {
        if (name(method) == text) {
            return method;
        }
    }
    return std::nullopt;
}

/**
 **/
std::expected<void, v3d::type::Failure> fits(const Skinning& skinning, const v3d::brep::BRep& geometry) {
    std::unordered_set<std::string> bound;
    for (const Skinning::Bind& bind : skinning.binds) {
        if (!v3d::brep::weight::groupNamed(geometry, bind.group)) {
            return v3d::type::fail("it binds the weight group '" + bind.group + "', which its geometry does not have");
        }
        if (!bound.insert(bind.group).second) {
            return v3d::type::fail("it binds the weight group " + bind.group + " twice");
        }
        if (!finite(glm::dmat4(bind.matrix))) {
            return v3d::type::fail("the matrix of the weight group " + bind.group + " is not finite numbers");
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::deform
