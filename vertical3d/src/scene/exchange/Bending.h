/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/node/ShapeNode.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::exchange {

/**
 * Runs some deformers of a mesh item at each frame their motion covers, with what they read of
 * other items there.
 *
 * The frames run from the first key to the last of the curves that change what the deformers make:
 * those of their numbers, and those that move the items they read. A curve that moves a mesh and
 * every joint of its skin together is not one of them, since the skin's points stay the same. Nor
 * is one that moves a mesh and its lattice together, or a mesh and the one it wraps. With no such
 * curve there is one frame.
 **/
class Bending final {
 public:
    using Geometry = boost::shared_ptr<const v3d::brep::BRep>;

    /**
     * The frames that some curves have keys over. With no key, first is after last.
     **/
    struct Keyed final {
        float first = std::numeric_limits<float>::max();
        float last = std::numeric_limits<float>::lowest();
        bool moving = false;    /**< whether a curve has more than one key **/

        void take(const v3d::animation::Curve& curve);
        void take(const Keyed& other);
    };

    /**
     * Some deformers, each of the item's own, and the geometry they bend. One that is off is not
     * run, and reads nothing.
     **/
    struct Bent final {
        deform::Stack stack{};
        Geometry geometry{};
    };

    Bending(const Scene& scene, const item::Mesh& mesh, const Bent& bent);

    /**
     * The geometry before any deformer.
     **/
    const Geometry& geometry() const noexcept;

    /**
     * The deformers with the numbers they were given.
     **/
    const deform::Stack& stack() const noexcept;

    /**
     * The curves of the deformers' numbers.
     **/
    const Curves& curves() const noexcept;

    const std::vector<float>& frames() const noexcept;

    /**
     * The deformers with their numbers as they are at one of the frames.
     **/
    const deform::Stack& at(std::size_t frame) const;

    /**
     * @param place the deformer's place in the stack
     * @return whether a deformer is on, and its numbers or what it reads change over the frames
     **/
    bool moves(std::size_t place) const;

    /**
     * The world matrix that a reference of a deformer finds at a frame.
     *
     * @param place the deformer's place in the stack
     * @param reference the reference's place among the deformer's own
     * @return nothing when the reference finds no item, or reads something else
     **/
    std::optional<glm::mat4> world(std::size_t place, std::size_t reference, std::size_t frame) const;

    /**
     * The mesh at a frame as a stack bends it, with what the deformers read there.
     *
     * @param stack this one with other numbers, methods or switches. A deformer that was off stays
     *        without what it reads
     **/
    Geometry shape(const deform::Stack& stack, std::size_t frame);

 private:
    /**
     * What one deformer reads at one frame, each value under its name in the graph.
     **/
    using Reads = std::vector<std::optional<std::pair<graph::Name, graph::Value>>>;

    /**
     * What each deformer reads in an evaluation of the scene, by its place in the stack.
     *
     * @param sources what each reference of each deformer is read from
     **/
    std::vector<Reads> readAt(const Scene& scene, const evaluation::Evaluation& evaluation, const node::ShapeNode::Sources& sources) const;

    Bent bent_;
    Curves curves_;
    unsigned int mesh_;
    std::vector<float> frames_;
    std::vector<deform::Stack> stacks_;         /**< the stack at each frame **/
    std::vector<std::vector<Reads>> reads_;     /**< by frame, then by place in the stack **/
    std::vector<bool> led_;                     /**< by place, whether what the deformer reads moves **/
    graph::Graph graph_;
};

};  // namespace v3d::editor::scene::exchange
