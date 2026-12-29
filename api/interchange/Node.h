/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/figure/Part.h>
#include <api/type/Transform.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::interchange {

/**
 * One node of the hierarchy. Its placement is in its parent's space, or the scene's when it has
 * no parent. It may carry a mesh, a camera, a light or curves, each by its index in the scene,
 * and a node with none of them only groups its children.
 *
 * A node is seen and rendered unless its file says otherwise. A node that is not seen is not
 * rendered either. A node that is seen and not rendered is a guide or a stand-in for something
 * else. What a node's flags hide, they hide beneath it too.
 **/
struct Node {
    /**
     * The order a rotation turns about the node's three axes, read from the first letter to
     * the last. XYZ turns about x first, then y, then z, each about the parent's axes.
     **/
    enum class Order : std::uint8_t { XYZ, XZY, YXZ, YZX, ZXY, ZYX };

    std::string name;
    bool visible = true;   /**< whether the node is seen at all **/
    bool renders = true;   /**< whether a render draws it **/
    /**
     * Always a node earlier in the list, so a parent is met before its children.
     **/
    std::optional<std::size_t> parent;
    v3d::type::Transform placement;
    /**
     * The order the file turns the node in. A format that turns by a quaternion or a matrix says
     * none, and the node is XYZ. The placement's rotation is the same whatever the order.
     **/
    Order order = Order::XYZ;
    std::optional<std::size_t> mesh;
    /**
     * The weight at rest of each of the mesh's targets, in their order. It is empty when every
     * weight is zero, or the mesh has no targets.
     **/
    std::vector<float> weights {};
    /**
     * The skin the node's mesh wears, by its index in the scene. A node with no mesh has none.
     **/
    std::optional<std::size_t> skin {};
    std::optional<std::size_t> camera;
    std::optional<std::size_t> light;
    std::optional<std::size_t> curves;
    /**
     * What the node's mesh is of a cut-out figure that is written as meshes, or none. Only the USD
     * writer reads it.
     **/
    std::optional<figure::Part> part {};
};

};  // namespace v3d::interchange
