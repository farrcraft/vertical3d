/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Declaration.h"
#include "Reads.h"
#include "Value.h"

namespace v3d::editor::scene::graph {

/**
 * How one value of a graph is made from others. Each kind of node is a class derived from this
 * one, and the graph needs no change for a new kind.
 *
 * A node never changes once it is made. What it makes depends on what it declared and on nothing
 * else, so a node holds no pointer to the scene or to an item. A value an artist authored is an
 * input like any other. compute() is called from any thread, and from several at once.
 **/
class Node {
 public:
    /**
     * @throws std::invalid_argument when an input's earlier time is not a finite number of frames
     *         above 0, or its first frame is not finite
     **/
    explicit Node(const Declaration& declaration);
    virtual ~Node() = default;

    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;
    Node(Node&&) = delete;
    Node& operator=(Node&&) = delete;

    const Declaration& declaration() const noexcept;

    /**
     * Make the node's value from its inputs.
     **/
    virtual Value compute(const Reads& reads) const = 0;

    /**
     * @return whether running the node takes long enough to be worth waking a thread for, such as
     *         one that visits every point of a mesh
     **/
    virtual bool heavy() const noexcept;

 private:
    Declaration declaration_;
};

};  // namespace v3d::editor::scene::graph
