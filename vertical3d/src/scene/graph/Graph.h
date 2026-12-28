/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Cache.h"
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
 * frame, and is computed once for all of them. The results of a value that depends on the frame are
 * kept for each frame it was computed at, so a frame evaluated again computes nothing. A change
 * drops them at every frame.
 *
 * **The bound.** What is kept for one frame each has a bound in bytes, past which the results used
 * longest ago are dropped. Those the last evaluation used at its own frame are kept whatever they
 * take. A value that is the same at every frame is not counted.
 *
 * **Overlays.** A value that was set can have another laid over it, for the evaluations that ask
 * for overlays. What those make from it is kept apart, so an overlay that comes or goes drops
 * nothing the other evaluations made. It is not part of any earlier time a node reads.
 *
 * **Cycles.** No node may depend on its own value at the same frame. A node may read its own
 * value at an earlier one.
 *
 * A graph is used on one thread. Only evaluate() keeps a result, once every node has run.
 **/
class Graph final {
 public:
    using Nodes = std::vector<boost::shared_ptr<const Node>>;

    /**
     * Whether an evaluation reads the overlays.
     **/
    enum class Overlays : std::uint8_t { Ignored, Read };

    /**
     * Set a value no node makes, or change it.
     *
     * @throws std::invalid_argument when a node makes the value of that name
     **/
    void set(const Name& name, const Value& value);

    /**
     * Lay a value over one that was set, in place of any other laid over it.
     *
     * @throws std::invalid_argument when no value of that name was set
     **/
    void overlay(const Name& name, const Value& value);

    /**
     * Take away what was laid over a value, if anything was.
     **/
    void uncover(const Name& name);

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
     * An evaluation that steps through many earlier frames holds no more of them at once than what
     * is still to be read and the bound allows.
     *
     * @return the values, in the order they are named
     * @throws std::invalid_argument when the frame is not finite, or is too large for an input's
     *         earlier time to be a different frame
     * @throws std::logic_error when a name wanted, or an input of a node it needs, is not in the
     *         graph
     **/
    std::vector<Value> evaluate(const std::vector<Name>& wanted, float frame, Overlays overlays = Overlays::Ignored);

    /**
     * @return what the last evaluation to end computed, in the order it did. A value computed at
     *         several frames is named once for each
     **/
    const std::vector<Name>& computed() const noexcept;

    /**
     * @return whether a value the graph holds depends on the frame
     **/
    bool timed(const Name& name) const;

    /**
     * @return the frames at which every value that depends on the frame is kept, rising, and none
     *         when no value does. A frame kept only from overlays is not one
     **/
    std::vector<float> frames() const;

    /**
     * @return how many times a value was set, or a node was put or removed. An overlay is not
     *         counted
     **/
    std::uint64_t changes() const noexcept;

    /**
     * How many bytes the results kept for one frame each may take. A lower bound is held to at
     * once.
     **/
    void bound(std::size_t bytes);

    /**
     * @return about how many bytes those results take
     **/
    std::size_t bytes() const noexcept;

    /**
     * Take every value out of the graph. The bound stays.
     **/
    void clear() noexcept;

 private:
    using Names = std::unordered_set<Name, Name::Hash>;

    /**
     * One value of the graph.
     **/
    struct Entry final {
        boost::shared_ptr<const Node> node{};   /**< what makes it, or empty for a value that was set **/
        std::optional<Value> value{};           /**< the value set, or the result kept for every frame **/
        std::optional<Value> overlay{};         /**< what is laid over a value that was set **/
        Cache::Results results{};               /**< the results kept for one frame each, or made from an overlay **/
        bool timed = false;                     /**< whether it depends on the frame **/
        bool overlaid = false;                  /**< whether it has an overlay or is made from one at the same frame **/
    };

    /**
     * One value at one frame. The frame is 0 for a value that does not depend on it.
     **/
    struct Moment final {
        Entry* entry;
        Cache::Time time;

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
        float frame = 0.0F;
        Found found{};
        std::vector<Moment> reused{};       /**< the results it starts from, in the order they were met **/
        std::vector<Moment> order{};
        std::unordered_map<Moment, std::size_t, Moment::Hash> unread{};     /**< how many reads are left of each value at an earlier frame **/
        std::vector<Moment> spent{};        /**< the values with no read left, those not yet let go from spentFrom on **/
        std::size_t spentFrom = 0;
        std::size_t spentBytes = 0;         /**< what those take **/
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
     * @return whether an entry has an overlay, or reads at the same frame a value made from one
     **/
    bool overlaid(const Entry& entry) const;

    /**
     * Drop what overlays made of some names, and find again whether each is made from one. They
     * include every value made from any of them.
     **/
    void cover(const Names& names);

    /**
     * Set a flag on each of some names that takes it, and on every value made from one that does
     * and takes it as well.
     **/
    void spread(const Names& names, bool Entry::* flag, const std::function<bool(const Entry&)>& takes);

    /**
     * Take a node's name from the readers of each of its inputs.
     **/
    void unread(const Node& node);

    /**
     * The value of a name at a frame. The reader is null for a name asked for from outside.
     **/
    Moment moment(const Name& name, const Cache::Time& time, const Node* reader);

    /**
     * What an input is read from by a node computed at a frame, or nothing when it is absent.
     **/
    std::optional<Moment> source(const Node& node, const Input& input, const Cache::Time& time);

    /**
     * Find what has to be computed for some values, and in what order.
     **/
    Plan plan(const std::vector<Moment>& wanted, float frame);

    /**
     * Start ordering a value, unless it is already ordered or needs no computing.
     **/
    static void enter(const Moment& moment, Plan* plan);

    /**
     * The one value a moment has at every frame, or null when it has none yet or depends on the
     * frame or on an overlay.
     **/
    static const Value* constant(const Moment& moment);

    /**
     * The value of a moment that is planned for: the constant one, or else the one found.
     **/
    static const Value& read(const Moment& moment, const Found& found);

    /**
     * Compute one value from those found.
     **/
    Value compute(const Moment& moment, const Found& found);

    /**
     * Count the reads a value at one moment made of those at earlier frames, and let go of what has
     * no read left, the first spent first, down to the bound.
     **/
    void release(const Moment& moment, Plan* plan);

    /**
     * Keep the results an evaluation found, those of its own frame as the ones used last.
     **/
    void keep(const Plan& plan);

    std::unordered_map<Name, Entry, Name::Hash> entries_;
    // the values made from each name, which the graph may not hold a value for
    std::unordered_map<Name, Names, Name::Hash> readers_;
    std::vector<Name> computed_;
    Cache cache_;
    std::size_t timed_ = 0;         // how many values depend on the frame
    std::uint64_t changes_ = 0;
};

};  // namespace v3d::editor::scene::graph
