/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

namespace v3d::editor::scene::node {

/**
 * Makes a mesh item's deform::Stack at a frame. A stack with no curves is the one the item holds. A
 * keyed one takes each curve's value at the frame, held within its setting's range, but for the
 * numbers an edit is pending on.
 **/
class StackNode final : public graph::Node {
 public:
    static constexpr const char* OUTPUT = "stack";              /**< the deform::Stack the node makes **/
    static constexpr const char* AUTHORED = "authored stack";   /**< the deform::Stack the item holds **/
    static constexpr const char* CURVES = "stack curves";       /**< the PoseNode::Curves of the deformers' numbers **/
    static constexpr const char* PENDING = "stack pending";     /**< the PoseNode::Pending of the deformers' numbers **/

    /**
     * @param id the item's id
     * @param keyed whether a curve drives any of the deformers' numbers
     **/
    StackNode(unsigned int id, bool keyed);

    graph::Value compute(const graph::Reads& reads) const override;

 private:
    static graph::Declaration declare(unsigned int id, bool keyed);

    bool keyed_;
};

};  // namespace v3d::editor::scene::node
