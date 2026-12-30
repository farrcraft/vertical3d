/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::node {

/**
 * Makes the geometry a mesh item shows, by running its deformers in order on the points of the
 * geometry it holds. With no deformer on, it is the geometry the item holds, and not a copy.
 *
 * A deformed copy has the same parts, attributes and slots, under the same numbers, but for the
 * targets of blend shapes and a held shape, which are left out. Each face with a moved point takes
 * the normal its points give. A corner's own normal is held relative to the faces round it, so it
 * follows them.
 *
 * A deformer that refers to other results is given those the node reads for it.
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
     * What one reference of a deformer is read from.
     **/
    struct Source final {
        unsigned int item = 0;      /**< the item's id, or 0 when there is nothing to read **/
        deform::Reference::Result result = deform::Reference::Result::World;
    };

    /**
     * One for each reference of each deformer, on or off, in the order the stack runs them. A
     * reference past the end finds nothing.
     **/
    using Sources = std::vector<Source>;

    /**
     * @return which value of an item a reference to one of its results is read from
     **/
    static const char* valueOf(deform::Reference::Result result) noexcept;

    /**
     * @param id the item's id
     * @param deformed whether the item has deformers, whose stack the node then reads
     * @param sources what the stack's deformers refer to
     **/
    ShapeNode(unsigned int id, bool deformed, const Sources& sources);

    graph::Value compute(const graph::Reads& reads) const override;

    /**
     * @return whether the item has deformers, which visit every point
     **/
    bool heavy() const noexcept override;

 private:
    static graph::Declaration declare(unsigned int id, bool deformed, const Sources& sources);

    /**
     * What each reference of each deformer finds, as Sources lists them.
     **/
    std::vector<deform::Kind::Found> found(const graph::Reads& reads) const;

    bool deformed_;
    Sources sources_;
};

};  // namespace v3d::editor::scene::node
