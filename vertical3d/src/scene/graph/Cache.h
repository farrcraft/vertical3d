/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <vector>

#include "Value.h"

namespace v3d::editor::scene::graph {

/**
 * The results a graph keeps of the values that are not the same at every frame, up to a bound in
 * bytes. Past the bound, it drops those that were used longest ago.
 *
 * What a result was made from is not its concern: the graph drops the results a change reaches.
 **/
class Cache final {
 public:
    /**
     * Which result of a value one is.
     **/
    struct Time final {
        float frame = 0.0F;
        bool overlaid = false;      /**< whether it was made from an overlay **/

        auto operator<=>(const Time& other) const = default;
    };

    class Results;

 private:
    /**
     * One result, and whose it is.
     **/
    struct Kept final {
        Results* of;
        Time time;
        Value value;
        std::uint64_t turn = 0;     /**< the turn it was last used in as one of those spared, or 0 **/
    };

    using Order = std::list<Kept>;

 public:
    /**
     * Where the results of one value are, by their time. They are dropped before this ends, since
     * the cache points to it.
     **/
    class Results final {
     public:
        Results() = default;
        ~Results() = default;
        Results(const Results&) = delete;
        Results& operator=(const Results&) = delete;
        Results(Results&&) = delete;
        Results& operator=(Results&&) = delete;

     private:
        friend class Cache;

        std::map<Time, Order::iterator> at_;
    };

    /**
     * The bound of a new cache.
     **/
    static constexpr std::size_t BOUND = std::size_t{ 1 } << 30U;

    Cache() = default;
    ~Cache() = default;
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;
    Cache(Cache&&) = default;
    Cache& operator=(Cache&&) = default;

    /**
     * @return a result, or null when it is not kept. This is not a use of it
     **/
    static const Value* find(const Results& results, const Time& time);

    /**
     * Begin another turn, such as an evaluation. The results spared until now are spared no longer.
     **/
    void turn() noexcept;

    /**
     * Whether a result stays, whatever it takes, until the next turn.
     **/
    enum class Hold : std::uint8_t { Bounded, Spared };

    /**
     * Keep a result, as the one used last. One kept already stays, and is used.
     **/
    void keep(Results* results, const Time& time, const Value& value, Hold hold);

    /**
     * Drop every result of a value, or those alone that were made from an overlay.
     **/
    void drop(Results* results) noexcept;
    void dropOverlaid(Results* results) noexcept;

    /**
     * Drop the results used longest ago, but for those spared, until the rest are within the bound.
     **/
    void trim();

    /**
     * Forget every result. The graph drops the values they are of at the same time.
     **/
    void clear() noexcept;

    /**
     * How many bytes the results may take. A lower bound is held to from the next trim().
     **/
    std::size_t bound() const noexcept;
    void bound(std::size_t bytes) noexcept;

    /**
     * @return about how many bytes the results take
     **/
    std::size_t bytes() const noexcept;

    /**
     * @return about how many bytes the results of one frame take, on average, or 0 when there are
     *         none
     **/
    std::size_t frameBytes() const noexcept;

    /**
     * @return the frames with a result of at least this many values, leaving out those made from an
     *         overlay, rising
     **/
    std::vector<float> frames(std::size_t values) const;

 private:
    /**
     * What a result takes: its value, and its places in the tables.
     **/
    static std::size_t taken(const Kept& kept) noexcept;

    /**
     * Take a result out of the order and the counts, and leave its value's table to the caller.
     **/
    void forget(const Order::const_iterator& kept) noexcept;

    Order order_;                           // the one used last is first
    std::map<float, std::size_t> frames_;   // how many values have a result at each frame that no overlay made
    std::uint64_t turn_ = 1;
    std::size_t bytes_ = 0;
    std::size_t bound_ = BOUND;
};

};  // namespace v3d::editor::scene::graph
