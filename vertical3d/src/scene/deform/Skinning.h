/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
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

};  // namespace v3d::editor::scene::deform
