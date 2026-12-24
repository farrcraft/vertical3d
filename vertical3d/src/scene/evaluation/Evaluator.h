/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <expected>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Evaluation.h"

/**
 * What the items of a scene show at a frame, and how it is found.
 **/
namespace v3d::editor::scene::evaluation {

/**
 * Finds the pose and the placement of every item of a scene, computing again only what a change
 * reaches.
 *
 * It keeps a graph of two results for each item. The pose is made from the values the item holds
 * and its curves. The placement is made from the pose and the placement of the item's parent. A
 * change to one item therefore computes that item and what is beneath it, and a new frame
 * computes the keyed items and what is beneath them.
 *
 * It is told of every change by the scene it belongs to, and holds no pointer to an item. Each
 * item is named by its id(). An id it was not given, or was told to remove, is refused with
 * std::out_of_range.
 **/
class Evaluator final {
 public:
    /**
     * The curves of one item, each by the path of the property it drives.
     **/
    using Curves = std::map<std::string, v3d::animation::Curve>;

    /**
     * Hold an item, with no parent and no curves. An item already held is left as it is.
     **/
    void add(const item::Item& item);

    /**
     * Drop an item. The items beneath it are dropped as well, or given another parent, before the
     * next evaluation.
     **/
    void remove(unsigned int id);

    /**
     * Drop every item.
     **/
    void clear() noexcept;

    /**
     * Put one item beneath another, or beneath none when the parent is 0.
     *
     * @return a failure, changing nothing, when the parent is the child or is placed by it
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> parent(unsigned int child, unsigned int parent);

    /**
     * Set every curve of an item. An empty set leaves the item with the values it holds.
     **/
    void curves(unsigned int id, const Curves& curves);

    /**
     * Take the values an item holds now, and which of its properties show them over their curves.
     * Values that are the ones taken before change nothing.
     **/
    void update(const item::Item& item, const std::set<std::string>& pending);

    /**
     * Find every item at a frame.
     *
     * @throws std::invalid_argument when the frame is not finite
     **/
    Evaluation evaluate(float frame);

    /**
     * @return the results the last evaluation computed, leaving out those it had kept
     **/
    const std::vector<graph::Name>& computed() const noexcept;

 private:
    /**
     * What the graph was last given for one item.
     **/
    struct Held final {
        item::Item::Kind kind;
        Pose authored;
        std::set<std::string> pending{};
        bool keyed = false;     /**< whether any curve drives the item **/
    };

    graph::Graph graph_;
    std::map<unsigned int, Held> held_;
};

};  // namespace v3d::editor::scene::evaluation
