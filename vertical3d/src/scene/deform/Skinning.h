/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::deform {

/**
 * What one skin follows, and how it blends what they do.
 **/
struct Skinning final {
    /**
     * How the motions of a point's joints are blended.
     **/
    enum class Method : std::uint8_t {
        Linear,         /**< the points each joint would give are averaged, as a game does it **/
        DualQuaternion  /**< the turns and moves are averaged, which keeps the volume of a twist **/
    };

    /**
     * Every method, in the order a list offers them.
     **/
    static constexpr std::array<Method, 2> METHODS = { Method::Linear, Method::DualQuaternion };

    /**
     * The joint a weight group follows, and where it stood when the mesh was bound to it.
     **/
    struct Bind final {
        std::string group;          /**< the group's name in the geometry **/
        std::int64_t joint = 0;     /**< the joint's document id **/
        glm::mat4 matrix{ 1.0F };   /**< from the mesh item's own space to the joint's, at the bind **/

        bool operator==(const Bind& other) const = default;
    };

    Method method = Method::Linear;
    std::vector<Bind> binds{};      /**< one for each group at most. Several groups can follow one joint **/

    bool operator==(const Skinning& other) const = default;
};

/**
 * @return the name a document and a script call a method by: "linear" or "dual_quaternion"
 **/
std::string_view name(Skinning::Method method) noexcept;

/**
 * @return the method a name gives, or nothing for a name that is not one
 **/
std::optional<Skinning::Method> methodNamed(std::string_view text) noexcept;

/**
 * Whether a skin's binds are ones a geometry can have: each names one of its weight groups, which
 * no other bind names, and has a matrix of finite numbers.
 *
 * @return nothing, or a failure that says which bind is wrong
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> fits(const Skinning& skinning, const v3d::brep::BRep& geometry);

};  // namespace v3d::editor::scene::deform
