/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

/**
 * How each part of a cut-out figure is written.
 **/
namespace v3d::interchange::rig::write::internal {

/**
 * Where a figure's joints stand in a file: in the rig's setup pose, and as their nodes place them.
 **/
struct Setup final {
    std::vector<std::size_t> nodes{};     /**< by joint: its node **/
    std::vector<glm::mat3> setup{};       /**< by joint: its place in the rig's space at the setup pose **/

    /**
     * By joint: whether its node is a child of its parent joint's, or of the rig's space. The node
     * then holds the joint's setup and its keys.
     **/
    std::vector<bool> direct{};

    /**
     * By joint: where its node stands in the rig's space, which leaves out the joint's shear and
     * what it does not inherit.
     **/
    std::vector<glm::mat4> placed{};
    std::optional<std::size_t> space{};  /**< the node the root joints are children of, or none at the top of the scene **/
    bool hidden{ false };                /**< whether a node above the figure is hidden **/

    /**
     * @param scene the figure's scene
     * @param figure the figure
     * @param taken the nodes that are joints of the figures before it
     * @return where the joints stand, or why the file cannot hold them
     **/
    static std::expected<Setup, v3d::type::Failure> of(const Scene& scene, const figure::Figure& figure, const std::set<std::size_t>& taken);

    /**
     * @return whether a joint has a size at rest, without which nothing can be measured from it
     **/
    bool sized(std::uint16_t joint) const;

    /**
     * The matrix that takes a mesh's points to a joint's node, as a glTF skin holds it.
     *
     * @param joint the joint
     * @param bind from the points' space to the joint's own at the pose they were bound in
     **/
    glm::mat4 inverseBind(std::uint16_t joint, const glm::mat3& bind) const;
};

};  // namespace v3d::interchange::rig::write::internal
