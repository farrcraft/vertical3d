/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Declaration.h"
#include "Input.h"
#include "Name.h"
#include "Node.h"
#include "Value.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::graph {

/**
 * Values computed from other values, each made again only when something it was made from changes.
 *
 * A value is either set from outside, as what an artist authored is, or made by a node. The order
 * nodes are computed in comes from what they declare, whatever order they were put in.
 *
 * **Changes.** Setting a value, or putting or removing a node, drops every value made from it,
 * through any number of nodes. Nothing is computed until it is asked for.
 *
 * **Time.** A value depends on the frame when its node reads the frame, reads an input at an
 * earlier time, or reads a value that depends on the frame. Any other value is the same at every
 * frame, and is computed once for all of them. One result is kept of each value that depends on
 * the frame: the latest frame the last evaluation to use the value reached.
 *
 * **Cycles.** No node may depend on its own value at the same frame. A node may read its own
 * value at an earlier one.
 *
 * A graph is used on one thread.
 **/
class Graph final {
 public:
    using Nodes = std::vector<boost::shared_ptr<const Node>>;

    /**
     * Set a value no node makes, or change it.
     *
     * @throws std::invalid_argument when a node makes the value of that name
     **/
    void set(const Name& name, const Value& value);

    /**
     * Put nodes in the graph together, each in the place of the node that makes the same value, if
     * there is one. A node may name an input the graph does not hold yet.
     *
     * @return a failure, changing nothing, when the nodes would make a cycle
     * @throws std::invalid_argument for an empty pointer, two nodes that make one value, or a node
     *         that makes a value that was set
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> put(const Nodes& nodes);

    /**
     * The cycle that putting nodes in the graph would make.
     *
     * @return the values of one cycle, each made from the one after it and the last from the
     *         first, or none when there is no cycle
     * @throws std::invalid_argument for what put() refuses with one
     **/
    std::vector<Name> cycle(const Nodes& nodes) const;

    /**
     * Take a value out of the graph, with the node that makes it. What reads it cannot be computed
     * until the name has a value again.
     *
     * @return whether there was a value of that name
     **/
    bool remove(const Name& name);

    /**
     * Find values at a frame, computing those that are not kept and what they need. When a node
     * throws, the exception is passed on and the graph keeps what it had.
     *
     * @return the values, in the order they are named
     * @throws std::invalid_argument when the frame is not finite, or is too large for an input's
     *         earlier time to be a different frame
     * @throws std::logic_error when a name wanted, or an input of a node it needs, is not in the
     *         graph
     **/
    std::vector<Value> evaluate(const std::vector<Name>& wanted, float frame);

    /**
     * @return what the last evaluation to end computed, in the order it did. A value computed at
     *         several frames is named once for each
     **/
    const std::vector<Name>& computed() const noexcept;

    /**
     * Take every value out of the graph.
     **/
    void clear() noexcept;

 private:
    using Names = std::unordered_set<Name, Name::Hash>;

    /**
     * One value of the graph.
     **/
    struct Entry final {
        boost::shared_ptr<const Node> node{};   /**< what makes it, or empty for a value that was set **/
        std::optional<Value> value{};           /**< the value set, or the result kept **/
        float frame = 0.0F;                     /**< the frame of the result, or 0 when it does not depend on it **/
        bool timed = false;                     /**< whether it depends on the frame **/
    };

    /**
     * One value at one frame. The frame is 0 for a value that does not depend on it.
     **/
    struct Moment final {
        Entry* entry;
        float frame;

        bool operator==(const Moment& other) const = default;

        /**
         * Hashes a moment, so that a table can be keyed by one.
         **/
        struct Hash final {
            std::size_t operator()(const Moment& moment) const noexcept;
        };
    };

    using Found = std::unordered_map<Moment, Value, Moment::Hash>;

    /**
     * What an evaluation has to do: the values it starts from, but for those kept for every
     * frame, and what to compute, each after everything it reads.
     **/
    struct Plan final {
        Found found{};
        std::vector<Moment> order{};
        std::unordered_set<Moment, Moment::Hash> ordered{};
        std::vector<std::pair<Moment, std::size_t>> path{};     /**< what is being ordered, with the next input of each **/
    };

    /**
     * Throw for nodes put() cannot take.
     **/
    void check(const Nodes& nodes) const;

    /**
     * What the node that makes a value declares, one of the new nodes before one of the graph's.
     * It is null for a value no node makes.
     **/
    const Declaration* declared(const Name& name, const std::unordered_map<Name, const Node*, Name::Hash>& fresh) const;

    /**
     * @return some names, and every value made from them through any number of nodes
     **/
    Names dependents(const std::vector<Name>& names) const;

    /**
     * Forget the results kept for some names, and find again whether each depends on the frame.
     * They include every value made from any of them.
     **/
    void reset(const Names& names);

    /**
     * @return whether a node depends on the frame, by its own declaration or by an input
     **/
    bool timed(const Node& node) const;

    /**
     * Take a node's name from the readers of each of its inputs.
     **/
    void unread(const Node& node);

    /**
     * The value of a name at a frame. The reader is null for a name asked for from outside.
     **/
    Moment moment(const Name& name, float frame, const Node* reader);

    /**
     * What an input is read from by a node computed at a frame, or nothing when it is absent.
     **/
    std::optional<Moment> source(const Node& node, const Input& input, float frame);

    /**
     * Find what has to be computed for some values, and in what order.
     **/
    Plan plan(const std::vector<Moment>& wanted);

    /**
     * Start ordering a value, unless it is already ordered or needs no computing.
     **/
    static void enter(const Moment& moment, Plan* plan);

    /**
     * The value of a moment that is planned for: the one kept when it does not depend on the frame,
     * and otherwise the one found.
     **/
    static const Value& read(const Moment& moment, const Found& found);

    /**
     * Compute one value from those found.
     **/
    Value compute(const Moment& moment, const Found& found);

    /**
     * Keep the results an evaluation computed, and of each value that depends on the frame, the
     * latest it used.
     **/
    static void keep(const Found& found);

    std::unordered_map<Name, Entry, Name::Hash> entries_;
    // the values made from each name, which the graph may not hold a value for
    std::unordered_map<Name, Names, Name::Hash> readers_;
    std::vector<Name> computed_;
};

};  // namespace v3d::editor::scene::graph
