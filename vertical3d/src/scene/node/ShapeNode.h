/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::node {

/**
 * Makes the geometry a mesh item shows, by running its deformers in order on the points of the
 * geometry it holds. With no deformer on, it is the geometry the item holds, and not a copy.
 *
 * A deformed copy has the same parts, attributes and slots, under the same numbers. Each face with
 * a moved point takes the normal its points give. A corner's own normal is held relative to the
 * faces round it, so it follows them.
 **/
class ShapeNode final : public graph::Node {
 public:
    /**
     * A geometry, which the node does not change.
     **/
    using Geometry = boost::shared_ptr<const v3d::brep::BRep>;

    static constexpr const char* OUTPUT = "shape";          /**< the Geometry the node makes **/
    static constexpr const char* AUTHORED = "geometry";     /**< the Geometry the item holds **/

    /**
     * @param id the item's id
     * @param deformed whether the item has deformers, whose stack the node then reads
     **/
    ShapeNode(unsigned int id, bool deformed);

    graph::Value compute(const graph::Reads& reads) const override;

 private:
    static graph::Declaration declare(unsigned int id, bool deformed);

    bool deformed_;
};

};  // namespace v3d::editor::scene::node
