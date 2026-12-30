/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <limits>
#include <mutex>
#include <optional>
#include <queue>
#include <vector>

#include "Node.h"
#include "Pool.h"
#include "Value.h"

#include <boost/shared_ptr.hpp>
#include <boost/smart_ptr/enable_shared_from_this.hpp>

namespace v3d::editor::scene::graph {

/**
 * Nodes to run, and the values they start from, apart from the graph they came from. Nothing done
 * to the graph afterwards reaches it.
 *
 * It is filled on one thread with hold() and make(), and then run by finish() or start(). Nodes
 * that do not read each other run at once. Each node is given the same values however many threads
 * there are, so what it makes is the same.
 *
 * Work is made by boost::make_shared, since the pool's threads share it.
 **/
class Work final : public boost::enable_shared_from_this<Work> {
 public:
    /**
     * A value's place in the work.
     **/
    using Place = std::size_t;

    /**
     * The place of an input that is absent.
     **/
    static constexpr Place ABSENT = std::numeric_limits<Place>::max();

    /**
     * Whether a value is wanted once the work has ended, or only while nodes are still to read it.
     **/
    enum class Lasts : std::uint8_t { Kept, UntilRead };

    /**
     * @param bound how many bytes the values no node is still to read may take, but for those that
     *        are kept. Past it the first of them to be done with are let go
     **/
    explicit Work(std::size_t bound);

    /**
     * Take a value to start from.
     **/
    Place hold(const Value& value, Lasts lasts);

    /**
     * Take a node to run.
     *
     * @param from the place of each of the node's inputs, or ABSENT. All of them are already held
     *        or made by nodes taken before this one
     **/
    Place make(const boost::shared_ptr<const Node>& node, float frame, const std::vector<Place>& from, Lasts lasts);

    /**
     * Run what has not run, on this thread and any the pool has free, and return once nothing is
     * running. It can be called for work that start() began.
     **/
    void finish(Pool* pool);

    /**
     * Run it on the pool's threads alone, behind what other work has them do, and return at once.
     * The pool outlasts it.
     **/
    void start(Pool* pool);

    /**
     * Begin no other node, and drop what those that are running make.
     **/
    void stop() noexcept;

    /**
     * @return whether nothing is running, and nothing is left that can be
     **/
    bool ended() const;

    /**
     * Hand over what a node threw, or null. When several would throw, it is what the first of them
     * in the order they were taken did, as if they had run one after another. The work keeps
     * nothing of it, so one of the pool's threads never ends an exception its caller is reading.
     *
     * It is asked for once the work has ended, as value() is.
     **/
    std::exception_ptr failure();

    /**
     * @return the value at a place, or nothing when it was let go, or its node did not run or threw
     **/
    const std::optional<Value>& value(Place place) const;

 private:
    /**
     * This many ready nodes that are not heavy are worth waking a thread for.
     **/
    static constexpr std::size_t MANY = 256;

    static constexpr std::size_t NONE = std::numeric_limits<std::size_t>::max();

    /**
     * One value, and what reads it.
     **/
    struct Slot final {
        std::optional<Value> value{};
        Lasts lasts = Lasts::Kept;
        std::size_t reads = 0;          /**< how many reads are left **/
        std::size_t readers = NONE;     /**< the first of the Readers that wait for it, or NONE **/
    };

    /**
     * One step that waits for a value, in a list of those that do.
     **/
    struct Reader final {
        std::size_t step;
        std::size_t next;               /**< the next of the list, or NONE **/
    };

    /**
     * One node to run.
     **/
    struct Step final {
        boost::shared_ptr<const Node> node;
        float frame;
        std::vector<Place> from;
        Place to;
        std::size_t waits;              /**< how many of its inputs are still to be made **/
    };

    /**
     * What running a node gave: a value, or what it threw, or neither when the work was stopped.
     **/
    struct Made final {
        std::optional<Value> value{};
        std::exception_ptr failure{};
    };

    // each of the functions below but compute() is called with the mutex held

    /**
     * @return whether a step can run now
     **/
    bool ready() const;

    /**
     * Take the steps one thread runs next: a heavy one alone, or a share of the others.
     **/
    std::vector<std::size_t> take(const Pool& pool);

    /**
     * Take steps, run them with the mutex let go, and record what they made.
     **/
    void run(std::unique_lock<std::mutex>* lock, Pool* pool);

    /**
     * Ask the pool for as many threads as the steps that are left are worth. A light step can have
     * a heavy one behind it, so each that is ready counts while a heavy one is left.
     **/
    void call(Pool* pool);

    /**
     * What one of the pool's threads does.
     **/
    void help(Pool* pool);

    /**
     * Keep what a step made, and make ready what waited for it alone.
     **/
    void record(std::size_t step, const Made& made);

    /**
     * Run one step's node. The values it reads were recorded before the step was ready, and nothing
     * writes them until it is recorded itself.
     **/
    Made compute(const Step& step) const;

    std::vector<Slot> slots_;
    std::vector<Step> steps_;
    std::vector<Reader> readers_;
    std::size_t bound_;

    mutable std::mutex mutex_;
    std::condition_variable changed_;
    // the steps that wait for nothing, the one taken first ahead
    std::priority_queue<std::size_t, std::vector<std::size_t>, std::greater<>> next_;
    std::size_t heavy_ = 0;             // how many heavy steps no thread has taken
    std::size_t running_ = 0;           // how many threads are running steps
    std::size_t helpers_ = 0;           // how many of the pool's tasks are this work's
    bool background_ = false;           // whether no thread waits for it
    std::size_t limit_ = NONE;          // the first step that threw. None after it needs to run
    std::exception_ptr failure_;
    std::vector<Place> spent_;          // the values with no read left, those not yet let go from spentFrom_ on
    std::size_t spentFrom_ = 0;
    std::size_t spentBytes_ = 0;        // what those take
    std::atomic<bool> stopped_ = false;
};

};  // namespace v3d::editor::scene::graph
