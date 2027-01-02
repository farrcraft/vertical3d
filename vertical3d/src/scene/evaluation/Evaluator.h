/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Pool.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/node/ShapeNode.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Timeline.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Evaluation.h"
#include "Groups.h"
#include "Shape.h"

#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>
#include <glm/vec3.hpp>

/**
 * What the items of a scene show at a frame, and how it is found.
 **/
namespace v3d::editor::scene::evaluation {

/**
 * Finds the pose and the placement of every item of a scene, and the shape of every mesh item,
 * computing again only what a change reaches.
 *
 * It keeps a graph of two results for each item. The pose is made from the values the item holds
 * and its curves. The placement is made from the pose and the placement of the item's parent. A
 * change to one item therefore computes that item and what is beneath it, and a new frame
 * computes the keyed items and what is beneath them.
 *
 * A mesh item has two more. The stack is made from its deformers and the curves of their numbers.
 * The shape is made from the stack, the geometry the item holds and what its deformers read of
 * other results, such as a lattice's points. Changing a deformer computes no placement. Moving the
 * item computes its shape again only when a deformer reads where the item is.
 *
 * Each group of items that constraints join has one more, the places the constraints put them in.
 * The placement of an item that one poses is made from it too. A change to an item of a group
 * computes the group, and no other.
 *
 * The results of the frames evaluated are kept, up to a bound in bytes, so a frame evaluated again
 * computes nothing. A change drops those it reaches, at every frame. An item no curve reaches has
 * one result for every frame.
 *
 * Items that do not depend on each other are evaluated at once, on threads of the evaluator's own.
 * What they show is the same however many there are. ahead() has them evaluate the frames that play
 * next while the scene is drawn and edited.
 *
 * A pending edit is laid over the item's own values, for the evaluations that show edits. It drops
 * no result of the others.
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
     * Whether an evaluation shows the pending edits over their curves.
     **/
    enum class Edits : std::uint8_t { LeftOut, Shown };

    /**
     * @param threads how many threads it has, beside the one that calls. With 0, ahead() evaluates
     *        nothing
     **/
    explicit Evaluator(std::size_t threads = graph::Pool::spare());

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
     * Take the constraints that pose the items, in the order they are solved. The numbers are read
     * from the items, as update() takes them, and not from the list.
     *
     * They keep to constraint::Rules. One that names an item not held is idle until it is.
     **/
    void constrain(const constraint::List& list);

    /**
     * Set every curve of an item. An empty set leaves the item with the values it holds.
     **/
    void curves(unsigned int id, const Curves& curves);

    /**
     * Take the values an item holds now, and which of its properties show them over their curves.
     * Values that are the ones taken before change nothing. A mesh's geometry has changed when it
     * is another one or has counted a change. A value that a curve drives, and no edit is pending
     * on, is shown nowhere, so a change to it changes nothing either.
     *
     * Deformers that cycle() finds a cycle for are taken, and find none of what they refer to until
     * the cycle is gone.
     **/
    void update(const item::Item& item, const std::set<std::string>& pending);

    /**
     * The cycle a mesh item's shape would be in if it had some deformers.
     *
     * @return the ids of the items whose shapes make it, the item's own first and each made from
     *         the one after it, or none when there is no cycle
     **/
    std::vector<unsigned int> cycle(unsigned int id, const deform::Stack& deformers) const;

    /**
     * Find every item at a frame.
     *
     * @throws std::invalid_argument when the frame is not finite
     **/
    Evaluation evaluate(float frame, Edits edits = Edits::Shown);

    /**
     * Have the frames after a timeline's current one evaluated on the evaluator's threads, without
     * the pending edits, and return at once. After the last frame of the range comes the first. It
     * is called for each step of playback, and does nothing until the scene has been evaluated
     * since its last change.
     **/
    void ahead(const Timeline& timeline);

    /**
     * Keep the results of the frames that ahead() began and that have ended. evaluate() and ahead()
     * do so too.
     **/
    void collect();

    /**
     * @return how many of the frames ahead() began have not been collected
     **/
    std::size_t begun() const noexcept;

    /**
     * @return the frames whose every result is kept without the pending edits, rising. There is
     *         none when no curve reaches any item, since every frame then shows the same
     **/
    std::vector<float> frames() const;

    /**
     * How many bytes the results kept for one frame each may take. The latest evaluation's are kept
     * whatever they take.
     **/
    void bound(std::size_t bytes);

    /**
     * @return about how many bytes those results take
     **/
    std::size_t bytes() const noexcept;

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
        std::int64_t document;          /**< the item's document id **/
        unsigned int parent = 0;        /**< the item it is beneath, or 0 **/
        unsigned int solve = 0;         /**< the item that names the group whose constraints pose it, or 0 **/
        glm::vec3 tip{ 0.0F };          /**< where a joint's bone ends **/
        Pose authored;
        std::set<std::string> pending{};
        Curves curves{};                /**< the curves that drive the pose **/
        bool moving = false;            /**< whether any of its results depends on the frame **/
        node::ShapeNode::Geometry geometry{};   /**< a mesh's geometry, and empty for any other item **/
        std::uint64_t changes = 0;      /**< what the geometry had counted **/
        deform::Stack stack{};
        std::set<std::int64_t> refers{};    /**< the document id of each other item the stack refers to **/
        bool cut = false;               /**< whether the stack is in a cycle, and finds nothing it refers to **/
        Curves stackCurves{};           /**< the curves of the deformers' numbers **/
        std::set<std::string> stackPending{};
        Shape shape{};                  /**< the last shape the deformers made, or empty for none **/
        std::map<boost::weak_ptr<const v3d::brep::BRep>, std::uint64_t> revisions{};    /**< that of each shape they made that is still held **/
        std::uint64_t shapeChanges = 0; /**< what the geometry had counted when it was made **/
    };

    /**
     * @return the groups of the constraints, as the items are now
     **/
    Groups grouped() const;

    /**
     * Sort the constraints into groups again, and give the graph what has changed of them.
     * @param linked an item whose parent has changed, or 0 for none
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> regroup(unsigned int linked = 0);

    /**
     * Take the geometry and the deformers a mesh item holds now.
     **/
    void updateMesh(const item::Mesh& mesh, Held* held);

    /**
     * Give the graph an item's deformers with their curves and pending edits, and the nodes that
     * read them. It takes out what an item with no deformers does not need.
     **/
    void putDeformers(unsigned int id, Held* held);

    /**
     * Lay an item's pending edits over the values a pose or a stack reads, or take them away when
     * there is none.
     **/
    void coverPose(unsigned int id, const Held& held);
    void coverStack(unsigned int id, const Held& held);

    /**
     * Find which items depend on the frame, after a change to the graph.
     **/
    void sort();

    /**
     * Add the names of an item's results that an evaluation reads.
     **/
    static void name(unsigned int id, const Held& held, std::vector<graph::Name>* names);

    /**
     * Record which other items the deformers of an item refer to.
     **/
    void refer(unsigned int id, Held* held, const std::set<std::int64_t>& to);

    /**
     * Put the deformers of each item that refers to one of this document id, which has come or
     * gone.
     **/
    void putReferrers(std::int64_t document);

    /**
     * What each reference of a stack on an item is read from.
     **/
    node::ShapeNode::Sources sourcesOf(unsigned int id, const deform::Stack& stack) const;

    /**
     * The shape to hand on for a geometry the deformers made. One handed on before has the revision
     * it had. A new one has the last one's revision when it is the same, and a new revision
     * otherwise.
     **/
    Shape shaped(unsigned int id, Held* held, const node::ShapeNode::Geometry& geometry);

    graph::Graph graph_;
    std::map<unsigned int, Held> held_;
    // each item that has one, by its document id
    std::map<std::int64_t, unsigned int> documents_;
    // the items whose deformers refer to each document id, whether or not an item has it
    std::map<std::int64_t, std::set<unsigned int>> referrers_;
    constraint::List constraints_;
    Groups groups_;
    // how many shapes deformers have made. It never goes down, so an item taken out and put back
    // does not repeat a revision
    std::uint64_t shapes_ = 0;
    // what the items that do not depend on the frame show, and how many changes the graph had
    // counted when it was found
    boost::shared_ptr<const Evaluation> resting_;
    std::uint64_t rested_ = 0;
    // the results of the items that do depend on it, found at the same time
    std::vector<graph::Name> moving_;
};

};  // namespace v3d::editor::scene::evaluation
