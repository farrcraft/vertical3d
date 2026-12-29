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
#include "Pool.h"
#include "Value.h"
#include "Work.h"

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
 * **Threads.** A graph is used on one thread, its owner's, and has a pool of others that run nodes.
 * Nodes that do not read each other may run at once, and what they make is the same however many
 * threads there are. evaluate() returns once every node it needs has run. ahead() returns at once,
 * and has frames computed while the owner goes on. What it runs is given its values when it starts,
 * so a change to the graph neither waits for it nor reaches it. Only the owner's thread keeps a
 * result, and it keeps none that a change has reached since the computing began.
 **/
class Graph final {
 public:
    using Nodes = std::vector<boost::shared_ptr<const Node>>;

    /**
     * Whether an evaluation reads the overlays.
     **/
    enum class Overlays : std::uint8_t { Ignored, Read };

    /**
     * @param threads how many threads the pool has, beside the one that calls. With 0, ahead()
     *        computes nothing
     **/
    explicit Graph(std::size_t threads = Pool::spare());

    /**
     * Stop what is being computed, wait for the nodes that are running, and end the threads.
     **/
    ~Graph();

    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;
    Graph(Graph&&) = delete;
    Graph& operator=(Graph&&) = delete;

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
     * throws, the exception is passed on and the graph keeps what it had. When several would, it is
     * that of the first in the order computed() has. A frame that ahead() began is waited for, and
     * not computed again.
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
     * Have frames computed on the pool's threads, without the overlays, and return at once. It is
     * called again and again, such as once for each step of playback, and each call begins only a
     * few of them. It passes over those that are kept or that have begun, and computes nothing for
     * a graph a node threw in until something changes.
     *
     * The frames that are begun are the first of those given, as many as a part of the bound has
     * room for, so they do not push each other out. One that reads an earlier frame begins when no
     * other is being computed, since both might need the same earlier results.
     *
     * @param wanted every value that depends on the frame and is to be found
     * @param frames the frames, the one needed soonest first
     * @throws std::invalid_argument and std::logic_error as evaluate() does
     **/
    void ahead(const std::vector<Name>& wanted, const std::vector<float>& frames);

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
        std::uint64_t changed = 0;              /**< what changes() was when a change last reached it **/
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

    /**
     * Who runs a plan: evaluate(), which its owner waits for, or a thread that goes on while the
     * graph changes. The second is given copies of what changes in place.
     **/
    enum class Runs : std::uint8_t { Now, Behind };

    /**
     * What an evaluation has to do: the values it starts from and what to compute, each after
     * everything it reads.
     **/
    struct Plan final {
        /**
         * One value, and its place in the work.
         **/
        struct At final {
            Moment moment;
            Work::Place place;
        };

        /**
         * One value whose inputs are being found, with the places of those found so far.
         **/
        struct Open final {
            Moment moment;
            std::vector<Work::Place> from{};
        };

        float frame = 0.0F;
        Runs runs = Runs::Now;
        boost::shared_ptr<Work> work{};
        std::unordered_map<Moment, Work::Place, Moment::Hash> places{};     /**< but for those that are the same at every frame and known **/
        std::vector<At> reused{};           /**< the results it starts from, in the order they were met **/
        std::vector<At> order{};
        std::vector<Open> path{};
        std::vector<std::pair<Value, Value>> copies{};      /**< each copy it starts from, and what that is a copy of **/
        bool earlier = false;               /**< whether it reads a value of another frame **/
    };

    /**
     * A frame that is being computed while the graph may change. It names its values, since a
     * change can take their entries out.
     **/
    struct Flight final {
        /**
         * One result it makes.
         **/
        struct Made final {
            Name name;
            float frame;
            Work::Place place;
        };

        float frame;
        bool earlier;                       /**< as Plan has it **/
        std::uint64_t changes;              /**< what changes() was when it began **/
        std::uint64_t checked;              /**< what it was when the results were last found to be wanted **/
        boost::shared_ptr<Work> work;
        std::vector<Made> made;
        std::vector<std::pair<Value, Value>> copies;
    };

    /**
     * How many frames one call of ahead() begins. Finding what a frame needs is done on the owner's
     * thread, and must not hold up what it draws.
     **/
    static constexpr std::size_t BEGINS = 2;

    /**
     * The part of the bound the frames computed ahead may take, as one over this. The rest holds
     * the frames shown before, which are the first to be dropped.
     **/
    static constexpr std::size_t AHEAD = 4;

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
    Plan plan(const std::vector<Moment>& wanted, float frame, Runs runs);

    /**
     * The place of a value that is planned for or needs no computing, or nothing for one that is
     * still to be computed.
     **/
    static std::optional<Work::Place> place(const Moment& moment, Plan* plan);

    /**
     * Take a value the graph has into a plan, as a copy when it changes in place and the plan runs
     * behind.
     **/
    static Work::Place hold(const Moment& moment, const Value& value, Plan* plan);

    /**
     * How long a plan needs a value.
     **/
    static Work::Lasts lasts(const Moment& moment, const Plan& plan);

    /**
     * The one value a moment has at every frame, or null when it has none yet or depends on the
     * frame or on an overlay.
     **/
    static const Value* constant(const Moment& moment);

    /**
     * Keep the results an evaluation found, those of its own frame as the ones used last.
     **/
    void keep(const Plan& plan);

    /**
     * Have a frame computed on the pool's threads.
     **/
    void begin(const Plan& plan);

    /**
     * The entry a result of a flight is still right for, or null when a change has reached it
     * since.
     **/
    Entry* wanted(const Flight& flight, const Flight::Made& made);

    /**
     * Keep the results of a flight that has ended.
     **/
    void land(const Flight& flight);

    /**
     * @return whether a flight is of a frame, and no change has reached any of it
     **/
    bool current(const Flight& flight, float frame) const;

    std::unordered_map<Name, Entry, Name::Hash> entries_;
    // the values made from each name, which the graph may not hold a value for
    std::unordered_map<Name, Names, Name::Hash> readers_;
    std::vector<Name> computed_;
    Cache cache_;
    std::size_t timed_ = 0;         // how many values depend on the frame
    std::uint64_t changes_ = 0;
    std::vector<Flight> flights_;
    std::optional<std::uint64_t> failed_;   // what changes_ was when a frame begun ahead threw
    // it ends first, so that no node is running when the rest goes
    Pool pool_;
};

};  // namespace v3d::editor::scene::graph
