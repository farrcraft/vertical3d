/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>

#include <unordered_map>
#include <utility>

#include "Placed.h"
#include "Shape.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::evaluation {

/**
 * Where every item of a scene is, the value of every property a curve can drive, and the geometry
 * each mesh item shows, at the time the scene was evaluated for.
 *
 * It is a copy, keyed by each item's id(). An edit made after the evaluation does not
 * show in it, so a reader that has to see an edit evaluates the scene again after it. A geometry
 * no deformer changed is the exception, since it is shared with the item, as Shape says.
 **/
class Evaluation final {
 public:
    Evaluation() = default;

    /**
     * Start from another evaluation, which is shared and not copied. What is recorded in this one
     * shows over it.
     **/
    explicit Evaluation(boost::shared_ptr<const Evaluation> base) : base_(std::move(base)) {
    }

    /**
     * @return where the item of that id is, or the origin for an item the evaluation did not
     *         see. It is a copy, so it outlives the evaluation
     **/
    Placed placed(unsigned int id) const;

    /**
     * Record where an item is. The scene's evaluation calls this once for each item.
     **/
    void place(unsigned int id, const Placed& placed);

    /**
     * @return the item's placement, lens, emission and deformers' numbers as the evaluation found
     *         them, or as the item holds them when the evaluation did not see it
     **/
    Pose pose(const item::Item& item) const;

    /**
     * Record an item's pose. The scene's evaluation calls this once for each item.
     **/
    void pose(unsigned int id, const Pose& pose);

    /**
     * @return where an item is shown in its parent's space: where constraints put it, or where its
     *         own values do when none poses it, as Pose::stands() gives
     **/
    v3d::type::Transform stands(const item::Item& item) const;

    /**
     * @return the geometry a mesh item shows, after its deformers. For an item the evaluation did
     *         not see, it is the geometry the item holds
     **/
    Shape shape(const item::Mesh& mesh) const;

    /**
     * Record a mesh item's shape. The scene's evaluation calls this once for each mesh item.
     **/
    void shape(unsigned int id, const Shape& shape);

 private:
    boost::shared_ptr<const Evaluation> base_{};    /**< or empty for none **/
    std::unordered_map<unsigned int, Placed> placed_;
    std::unordered_map<unsigned int, Pose> poses_;
    std::unordered_map<unsigned int, Shape> shapes_;
};

/**
 * The rotation a matrix turns its axes by, with its scale and any shear taken out.
 *
 * The x axis keeps its direction, the y axis is made square to it, and the z axis is square
 * to both. For a matrix composed of a translation, a rotation and a positive scale, this is
 * the rotation it was composed from.
 **/
glm::quat orientation(const glm::mat4& matrix);

/**
 * A matrix's translation and orientation(), without its scale or shear.
 **/
glm::mat4 withoutScale(const glm::mat4& matrix);

/**
 * A matrix taken apart into a placement: its translation, its orientation(), and the scale
 * along the axes that orientation turns. Whatever shear the matrix holds is lost, because a
 * placement cannot hold one.
 **/
v3d::type::Transform placement(const glm::mat4& matrix);

};  // namespace v3d::editor::scene::evaluation
