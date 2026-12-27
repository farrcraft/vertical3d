/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/WeightKeys.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Baking.h"
#include "Deformed.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange {

/**
 * Puts what a mesh item's deformers do into what a format can hold.
 *
 * A blend shape is kept as a target with its weight when it can be, and every other deformer is
 * baked. A blend shape after the last deformer of another kind is kept. One before it is kept when
 * no such deformer after it moves, and the mesh's points then stay within reach() of where the
 * editor shows them at every frame. Its target is then as those deformers bend it.
 *
 * What is baked and does not move is part of the mesh at rest. What moves is the points and
 * normals at each frame, or the fewest targets found that keep every point within reach() and
 * every normal within NORMAL. A mesh with points at each frame keeps no blend shape, since no
 * format plays both.
 *
 * The mesh at rest is as the first frame has it. The frames run from the first key of the
 * deformers' curves to the last. A deformation runs once, and does not evaluate the scene. A
 * deformer that refers to other items therefore finds none of them, and is left out with a note.
 **/
class Deformation final {
 public:
    /**
     * How far a point may be from its place, over the size of the box round the mesh the item
     * holds, corner to corner. A mesh that fills a picture of 2,000 pixels is off by a pixel.
     **/
    static constexpr float POINT = 1.0F / 2000.0F;
    /**
     * How far the tip of a normal may be from its place, which turns it by five degrees at most.
     **/
    static constexpr float NORMAL = 0.0872F;

    /**
     * @param curves the item's curves. Those of its deformers' numbers are read
     * @param rate the timeline's frames a second
     **/
    Deformation(const item::Mesh& mesh, const Curves& curves, const Baking& baking, float rate);

    Deformed run();

    /**
     * How far a point may be from its place, in the mesh's units.
     **/
    float reach() const noexcept;

 private:
    using Geometry = boost::shared_ptr<const v3d::brep::BRep>;

    /**
     * Some of the stack's deformers, each by its place in the order.
     **/
    using Places = std::vector<std::size_t>;

    /**
     * The mesh as a stack bends it.
     **/
    Geometry shape(const deform::Stack& stack);

    /**
     * The mesh's points as a stack bends them, then the normal of each corner.
     **/
    std::vector<glm::vec3> surface(const deform::Stack& stack);

    /**
     * A stack with every weight of some blend shapes at zero.
     **/
    static deform::Stack without(deform::Stack stack, const Places& blends);

    /**
     * @return whether a deformer is on and is a blend shape
     **/
    bool blends(std::size_t place) const;

    /**
     * @return whether a deformer is on and its numbers change over the frames
     **/
    bool moves(std::size_t place) const;

    /**
     * Find the blend shapes to keep, in the order they run.
     **/
    Places kept();

    /**
     * @return whether the points stay within reach at every frame when some blend shapes are kept
     **/
    bool close(const Places& blends);

    /**
     * The targets of some blend shapes, one for each weight.
     **/
    std::vector<v3d::interchange::mesh::Target> targets(const Places& blends);

    /**
     * Take the targets' offsets, each times its weight at a frame, from a surface.
     **/
    void take(const std::vector<v3d::interchange::mesh::Target>& targets, const Places& blends, std::size_t frame,
        std::vector<glm::vec3>* surface) const;

    /**
     * The paths of the weights of some blend shapes, in the order of their targets.
     **/
    std::vector<std::string> weights(const Places& blends) const;

    /**
     * Put the motion into fitted targets or keyed points.
     *
     * @return what each baked deformer was baked into, for a note
     **/
    std::string bake(const Places& kept, Deformed* made);

    /**
     * The keys of the weights of some blend shapes as their curves have them, or none when keys
     * cannot hold them.
     **/
    std::optional<v3d::interchange::WeightKeys> keyed(const Places& blends) const;

    boost::shared_ptr<v3d::brep::BRep> geometry_;
    std::string name_;
    deform::Stack stack_;
    Curves curves_;
    Baking baking_;
    float rate_;
    float reach_;
    std::vector<v3d::brep::Index> corners_;
    std::vector<float> frames_;
    std::vector<deform::Stack> stacks_;     /**< the stack at each frame **/
    graph::Graph graph_;
};

};  // namespace v3d::editor::scene::exchange
